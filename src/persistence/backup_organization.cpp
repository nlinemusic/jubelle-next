#include "jubelle/persistence/backup_organization.h"
#include "manifest_internal.h"

#include <algorithm>
#include <array>
#include <limits>
#include <new>
#include <system_error>
#include <utility>

namespace jubelle::persistence {
namespace {
namespace fs = std::filesystem;
using Error = BackupOrganizationError;

core::Unexpected<Error> fail(Error error) noexcept {
    return core::Unexpected(error);
}

bool ascii(std::string_view text) noexcept {
    return std::all_of(text.begin(), text.end(), [](char c) {
        return static_cast<unsigned char>(c) < 128;
    });
}

char lower(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
}

bool forbidden(char c) noexcept {
    const auto u = static_cast<unsigned char>(c);
    return u < 32 || u == 127 || std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos;
}

bool reserved(std::string_view text) {
    std::string base(text.substr(0, text.find('.')));
    std::transform(base.begin(), base.end(), base.begin(), lower);
    while (!base.empty() && base.back() == ' ') base.pop_back();
    return base == "con" || base == "prn" || base == "aux" || base == "nul" ||
           (base.size() == 4 && (base.starts_with("com") || base.starts_with("lpt")) &&
            base[3] >= '1' && base[3] <= '9');
}

BackupOrganizationResult<std::string> ascii_fit(
    std::string_view input, std::size_t units, std::size_t bytes) {
    if (!ascii(input)) return fail(Error::unsupported_name);
    const auto limit = std::min(units, bytes);
    if (limit < 8) return fail(Error::invalid_name);
    std::string result;
    bool separator = false;
    for (char c : input) {
        if (forbidden(c)) c = '-';
        if (c == '-' || c == ' ') {
            if (separator) continue;
            separator = true;
        } else {
            separator = false;
        }
        if (result.empty() && (c == ' ' || c == '.' || c == '~')) continue;
        result.push_back(c);
        if (result.size() == limit) break;
    }
    while (!result.empty() && (result.back() == ' ' || result.back() == '.')) result.pop_back();
    if (result.empty()) result = "Untitled";
    // Device names with an extension must have their device stem changed.
    if (reserved(result)) {
        const auto dot = result.find('.');
        const auto pos = dot == std::string::npos ? result.size() : dot;
        if (result.size() + 2 > limit) result.resize(limit - 2);
        result.insert(std::min(pos, result.size()), " -");
    }
    return result;
}

BackupOrganizationResult<std::string> ascii_key(std::string_view input) {
    if (!ascii(input)) return fail(Error::unsupported_name);
    std::string key(input);
    std::transform(key.begin(), key.end(), key.begin(), lower);
    return key;
}

std::string utf8(const fs::path& path) {
    const auto value = path.u8string();
    return {reinterpret_cast<const char*>(value.data()), value.size()};
}

fs::path from_utf8(std::string_view value) {
    std::u8string converted;
    converted.reserve(value.size());
    for (char c : value) converted.push_back(static_cast<char8_t>(static_cast<unsigned char>(c)));
    return fs::path(converted);
}

bool valid_extension(std::string_view value) noexcept {
    return value.size() >= 2 && value.size() <= 16 && value.front() == '.' &&
           std::all_of(value.begin() + 1, value.end(), [](char c) {
               return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                      (c >= '0' && c <= '9');
           });
}

bool safe_component(std::string_view value) noexcept {
    return !value.empty() && value != "." && value != ".." &&
           !std::any_of(value.begin(), value.end(), forbidden) &&
           value.back() != ' ' && value.back() != '.' && detail::valid_utf8(value);
}

bool normalized_absolute(const fs::path& path) {
    if (!path.is_absolute() || path != path.lexically_normal()) return false;
    for (const auto& segment : path.relative_path()) {
        if (segment == "." || segment == "..") return false;
    }
    return true;
}

// Local date/time formatting independent of the process locale and time zone.
BackupOrganizationResult<std::string> timestamp(std::chrono::local_seconds instant) {
    using namespace std::chrono;
    const auto day = floor<days>(instant);
    if (day < local_days{year{1}/January/1} || day > local_days{year{9999}/December/31})
        return fail(Error::invalid_timestamp);
    const year_month_day date{day};
    const hh_mm_ss tod{instant - day};
    const std::array<int, 6> values{
        static_cast<int>(date.year()), static_cast<int>(static_cast<unsigned>(date.month())),
        static_cast<int>(static_cast<unsigned>(date.day())), static_cast<int>(tod.hours().count()),
        static_cast<int>(tod.minutes().count()), static_cast<int>(tod.seconds().count())};
    std::string result = "0000-00-00 00-00-00";
    const std::array<std::size_t, 6> ends{4, 7, 10, 13, 16, 19};
    for (std::size_t i = 0; i < values.size(); ++i) {
        auto value = values[i];
        const std::size_t width = i == 0 ? 4 : 2;
        for (std::size_t j = 0; j < width; ++j) {
            result[ends[i] - 1 - j] = static_cast<char>('0' + value % 10);
            value /= 10;
        }
    }
    return result;
}

bool missing(const std::error_code& ec) noexcept {
    return ec == std::errc::no_such_file_or_directory;
}

} // namespace

BackupNameRules ascii_backup_name_rules() noexcept { return {ascii_fit, ascii_key}; }

BackupOrganizationResult<BackupLocation> locate_score_backups(
    const fs::path& score, bool project_main_score, const fs::path& app_data_backups,
    std::string_view document_id) {
    try {
        if (!detail::valid_backup_identity(document_id)) return fail(Error::invalid_document);
        if (!normalized_absolute(score) || score.filename().empty()) return fail(Error::invalid_path);
        const auto parent = score.parent_path();
        auto extension = utf8(score.extension());
        if (!valid_extension(extension)) return fail(Error::invalid_name);
        auto folder = utf8(parent.filename());
        // [confirm] A score saved directly at a volume root has no parent name.
        if (folder.empty()) folder = utf8(score.stem());
        if (folder.empty() || !detail::valid_utf8(folder)) return fail(Error::invalid_name);
        fs::path directory;
        if (project_main_score) {
            directory = parent / "Backups";
        } else {
            if (!normalized_absolute(app_data_backups)) return fail(Error::invalid_path);
            directory = app_data_backups / from_utf8(document_id);
            if (directory == parent) return fail(Error::invalid_path);
        }
        return BackupLocation{std::move(directory), std::move(folder), std::move(extension), project_main_score};
    } catch (const std::bad_alloc&) {
        return fail(Error::out_of_memory);
    } catch (const fs::filesystem_error&) {
        return fail(Error::invalid_path);
    }
}

BackupOrganizationResult<void> ensure_backup_directory(const BackupLocation& location) {
    try {
        if (!normalized_absolute(location.directory)) return fail(Error::invalid_path);
        std::error_code ec;
        auto status = fs::symlink_status(location.directory, ec);
        if (ec && !missing(ec)) return fail(Error::inaccessible_folder);
        if (fs::exists(status)) {
            if (!fs::is_directory(status)) return fail(Error::inaccessible_folder);
            return {};
        }
        ec.clear();
        if (location.within_project) {
            // A vanished project must not be silently re-created by a backup.
            fs::create_directory(location.directory, ec);
        } else {
            fs::create_directories(location.directory, ec);
        }
        if (ec) return fail(Error::inaccessible_folder);
        status = fs::symlink_status(location.directory, ec);
        if (ec || !fs::is_directory(status)) return fail(Error::inaccessible_folder);
        return {};
    } catch (const std::bad_alloc&) {
        return fail(Error::out_of_memory);
    } catch (const fs::filesystem_error&) {
        return fail(Error::inaccessible_folder);
    }
}

BackupOrganizationResult<std::string> make_backup_filename(
    const BackupLocation& location, const BackupNameRequest& request,
    std::uint32_t number, BackupNameRules rules) {
    try {
        if (number == 0 || !rules.fit_derived || !rules.name_key ||
            !valid_extension(location.extension) || location.folder_name.empty() ||
            !detail::valid_utf8(location.folder_name))
            return fail(Error::invalid_name);
        auto stamp = timestamp(request.local_time);
        if (!stamp) return fail(stamp.error());
        std::string suffix = " " + stamp.value();
        if (number > 1) suffix += " (" + std::to_string(number) + ")";
        // Fixed reasons are supplied in English per R-63. Keep labels literal
        // when safe. [confirm] Custom labels with parentheses or non-ASCII
        // require the future shared version-history name policy.
        if (request.pinned_reason) {
            const auto reason = *request.pinned_reason;
            if (!ascii(reason)) return fail(Error::unsupported_name);
            if (!safe_component(reason) || reason.front() == ' ' ||
                reason.find_first_of("()") != std::string_view::npos ||
                std::all_of(reason.begin(), reason.end(), [](char c) { return c >= '0' && c <= '9'; }))
                return fail(Error::invalid_name);
            // Never silently shorten a pin reason.
            if (reason.size() > 200) return fail(Error::invalid_name);
            suffix += " (" + std::string(reason) + ")";
        }
        suffix += location.extension;
        if (suffix.size() > 247) return fail(Error::invalid_name);
        // The suffix is ASCII, so its UTF-16 and NFD UTF-8 costs are equal.
        auto prefix = rules.fit_derived(location.folder_name,
            std::min<std::size_t>(100, 255 - suffix.size()),
            std::min<std::size_t>(150, 255 - suffix.size()));
        if (!prefix) return fail(prefix.error());
        if (!safe_component(prefix.value()) || prefix.value().size() > 255 - suffix.size())
            return fail(Error::invalid_name);
        auto name = std::move(prefix).value();
        name += suffix;
        return name;
    } catch (const std::bad_alloc&) {
        return fail(Error::out_of_memory);
    }
}

BackupOrganizationResult<BackupDestination> choose_backup_destination(
    const BackupLocation& location, const BackupNameRequest& request, BackupNameRules rules) {
    try {
        if (!normalized_absolute(location.directory) || !rules.name_key || request.first_number == 0)
            return fail(Error::invalid_path);
        std::error_code ec;
        const auto status = fs::symlink_status(location.directory, ec);
        if (ec || !fs::is_directory(status)) return fail(Error::inaccessible_folder);
        fs::directory_iterator it(location.directory, ec), end;
        if (ec) return fail(Error::inaccessible_folder);
        std::unordered_set<std::string> occupied;
        for (; it != end; it.increment(ec)) {
            if (ec) return fail(Error::inaccessible_folder);
            auto key = rules.name_key(utf8(it->path().filename()));
            if (!key) return fail(key.error());
            occupied.emplace(std::move(key).value());
        }
        if (ec) return fail(Error::inaccessible_folder);
        auto number = request.first_number;
        for (std::size_t attempt = 0; attempt <= occupied.size(); ++attempt) {
            auto name = make_backup_filename(location, request, number, rules);
            if (!name) return fail(name.error());
            auto key = rules.name_key(name.value());
            if (!key) return fail(key.error());
            if (!occupied.contains(key.value()))
                return BackupDestination{location.directory / from_utf8(name.value()), number};
            if (number == std::numeric_limits<std::uint32_t>::max())
                return fail(Error::collision_exhausted);
            ++number;
        }
        return fail(Error::collision_exhausted);
    } catch (const std::bad_alloc&) {
        return fail(Error::out_of_memory);
    } catch (const fs::filesystem_error&) {
        return fail(Error::inaccessible_folder);
    }
}

BackupOrganizationResult<std::uintmax_t> measure_backup_storage(const fs::path& directory) {
    try {
        if (!normalized_absolute(directory)) return fail(Error::invalid_path);
        std::error_code ec;
        const auto status = fs::symlink_status(directory, ec);
        if (missing(ec) || (!ec && status.type() == fs::file_type::not_found)) return std::uintmax_t{0};
        if (ec || !fs::is_directory(status)) return fail(Error::inaccessible_folder);
        fs::recursive_directory_iterator it(directory, ec), end;
        if (ec) return fail(Error::inaccessible_folder);
        std::uintmax_t bytes = 0;
        for (; it != end; it.increment(ec)) {
            if (ec) return fail(Error::inaccessible_folder);
            const auto entry_status = it->symlink_status(ec);
            if (ec || entry_status.type() == fs::file_type::not_found)
                return fail(Error::inaccessible_folder);
            if (!fs::is_regular_file(entry_status)) continue;
            const auto size = it->file_size(ec);
            if (ec) return fail(Error::inaccessible_folder);
            const auto max = std::numeric_limits<std::uintmax_t>::max();
            bytes = size > max - bytes ? max : bytes + size;
        }
        if (ec) return fail(Error::inaccessible_folder);
        return bytes;
    } catch (const std::bad_alloc&) {
        return fail(Error::out_of_memory);
    } catch (const fs::filesystem_error&) {
        return fail(Error::inaccessible_folder);
    }
}

BackupOrganizationResult<std::optional<BackupStorageNotice>> BackupStorageWarnings::observe(
    std::string_view project_id, std::uintmax_t size_bytes) {
    try {
        if (!detail::valid_backup_identity(project_id)) return fail(Error::invalid_document);
        if (size_bytes <= threshold_bytes_) return std::optional<BackupStorageNotice>{};
        const bool first = warned_.emplace(project_id).second;
        if (!first) return std::optional<BackupStorageNotice>{};
        return std::optional<BackupStorageNotice>{BackupStorageNotice{size_bytes, threshold_bytes_}};
    } catch (const std::bad_alloc&) {
        return fail(Error::out_of_memory);
    }
}

} // namespace jubelle::persistence
