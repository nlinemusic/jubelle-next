#include "jubelle/persistence/backup_organization.h"
#include "manifest_internal.h"
#include "backup_path_internal.h"

#include <algorithm>
#include <array>
#include <limits>
#include <new>
#include <span>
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
    if (base == "con" || base == "prn" || base == "aux" || base == "nul" ||
        base == "conin$" || base == "conout$") return true;
    if (!base.starts_with("com") && !base.starts_with("lpt")) return false;
    const std::string_view digit = std::string_view(base).substr(3);
    return (digit.size() == 1 && digit[0] >= '1' && digit[0] <= '9') ||
           digit == "\xC2\xB9" || digit == "\xC2\xB2" || digit == "\xC2\xB3";
}

BackupOrganizationResult<std::string> ascii_fit(
    std::string_view input, std::size_t units, std::size_t bytes) {
    const auto limit = std::min(units, bytes);
    if (limit < 8) return fail(Error::invalid_name);
    if (!ascii(input)) {
        if (!detail::valid_utf8(input)) return fail(Error::invalid_name);
        // [confirm] Until the shared Unicode fitter exists, use a stable,
        // bounded ASCII label derived from the actual UTF-8 folder name.
        // This is not transliteration, normalization or document identity.
        // A short hash is only a naming aid; normal collision handling applies.
        const auto digest = sha256_hex(sha256(std::as_bytes(std::span(input.data(), input.size()))));
        const std::string_view tag = limit >= 23 ? "Backup-" : "B-";
        return std::string(tag) + digest.substr(0, std::min<std::size_t>(16, limit - tag.size()));
    }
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
        result.insert(pos, " -");
        if (result.size() > limit) result.resize(limit);
        while (!result.empty() && (result.back() == ' ' || result.back() == '.')) result.pop_back();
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

// UTF-8 has already been validated by the manifest helper. Count UTF-16
// units without depending on wchar_t width (Windows 16, POSIX usually 32).
std::size_t utf16_units(std::string_view text) noexcept {
    std::size_t units = 0;
    for (char c : text) {
        const auto lead = static_cast<unsigned char>(c);
        if ((lead & 0xc0u) == 0x80u) continue;
        units += lead >= 0xf0u ? 2u : 1u;
    }
    return units;
}

bool normalized_absolute(const fs::path& path) {
    if (!path.is_absolute() ||
        path.native().find(fs::path::value_type{}) != fs::path::string_type::npos ||
        path != path.lexically_normal()) return false;
    for (const auto& segment : path.relative_path()) {
        if (segment == "." || segment == "..") return false;
    }
    return true;
}

bool path_component_equal(const fs::path& a, const fs::path& b) {
#if defined(_WIN32)
    // Reject case aliases of the source path as a conservative extra check.
    // App-data root resolution still belongs to the platform/caller.
    const auto fold = [](wchar_t c) {
        return c >= L'A' && c <= L'Z' ? static_cast<wchar_t>(c + (L'a' - L'A')) : c;
    };
    auto ax = a, by = b;
    ax.make_preferred();
    by.make_preferred();
    auto x = ax.native(), y = by.native();
    std::transform(x.begin(), x.end(), x.begin(), fold);
    std::transform(y.begin(), y.end(), y.begin(), fold);
    return x == y;
#else
    return a == b;
#endif
}

fs::path comparison_path(const fs::path& path) {
#if defined(_WIN32)
    auto preferred = path;
    preferred.make_preferred();
    const auto& value = preferred.native();
    // Extended DOS/UNC paths have an alternate spelling for the same
    // directory. Compare that spelling without the namespace prefix.
    if (value.starts_with(LR"(\\?\UNC\)"))
        return fs::path(LR"(\\)" + value.substr(8));
    if (value.starts_with(LR"(\\?\)"))
        return fs::path(value.substr(4));
    return preferred;
#else
    return path;
#endif
}

bool path_prefix(const fs::path& prefix, const fs::path& full) {
    const auto left = comparison_path(prefix), right = comparison_path(full);
    auto a = left.begin(), b = right.begin();
    for (; a != left.end(); ++a, ++b) {
        if (b == right.end() || !path_component_equal(*a, *b)) return false;
    }
    return true;
}

bool same_path(const fs::path& a, const fs::path& b) {
    return path_prefix(a, b) && path_prefix(b, a);
}

// A trailing separator can cause symlink_status("link/") to inspect the
// target directory instead of the symlink; never accept such a backup path.
// Volume roots are not writable backup directories either.
bool valid_backup_directory(const fs::path& directory) {
    return normalized_absolute(directory) && !directory.filename().empty();
}

Error folder_error(const std::error_code& ec) noexcept {
    return ec == std::errc::filename_too_long ? Error::path_too_long : Error::inaccessible_folder;
}

// Keep short return paths unchanged for callers. For long Windows I/O paths,
// use fully qualified extended DOS/UNC syntax, never a device namespace or
// a relative path. No OS-specific header or additional dependency is needed.
BackupOrganizationResult<fs::path> io_path(const fs::path& path) {
    if (!normalized_absolute(path) || path.filename().empty()) return fail(Error::invalid_path);
#if defined(_WIN32)
    auto preferred = path;
    preferred.make_preferred();
    auto converted = detail::windows_backup_io_name(preferred.native());
    if (!converted) return fail(converted.error());
    return fs::path(std::move(converted).value());
#else
#if defined(__APPLE__)
    if (path.native().size() >= 1024) return fail(Error::path_too_long);
#endif
    return fs::path(path);
#endif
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

// A missing backup leaf is empty only while its containing directory is
// still available. A vanished project/volume is an unavailable measurement.
BackupOrganizationResult<void> require_directory(const fs::path& directory) {
    std::error_code ec;
    const auto status = fs::symlink_status(directory, ec);
    if (ec) return fail(folder_error(ec));
    if (!fs::is_directory(status)) return fail(Error::inaccessible_folder);
    return {};
}

bool usable_name_key(std::string_view key) noexcept {
    return !key.empty() && key.find('\0') == std::string_view::npos && detail::valid_utf8(key);
}

} // namespace

BackupOrganizationResult<std::wstring> detail::windows_backup_io_name(std::wstring_view value) {
    try {
        if (value.size() >= 32767) return fail(Error::path_too_long);
        if (value.find(L'\0') != std::wstring_view::npos ||
            value.find(L'/') != std::wstring_view::npos || value.empty() ||
            value.back() == L'\\') return fail(Error::invalid_path);
        const auto drive = [](std::wstring_view path) {
            return path.size() >= 3 &&
                   ((path[0] >= L'A' && path[0] <= L'Z') || (path[0] >= L'a' && path[0] <= L'z')) &&
                   path[1] == L':' && path[2] == L'\\';
        };
        const auto components = [](std::wstring_view tail, bool unc) -> BackupOrganizationResult<void> {
            // Prevent normal Win32 namespace aliases (ADS, device names,
            // trailing dots/spaces, repeated separators). Never silently
            // convert an ambiguous spelling into a different target.
            unsigned count = 0;
            while (!tail.empty()) {
                const auto end = tail.find(L'\\');
                const auto part = tail.substr(0, end);
                if (part.empty() || part.back() == L'.' || part.back() == L' ' ||
                    part.find_first_of(L"<>:\"/|?*") != std::wstring_view::npos)
                    return fail(Error::invalid_path);
                if (part.size() > 255) return fail(Error::path_too_long);
                std::string device;
                for (wchar_t ch : part)
                    if (ch < 32 || ch == 127) return fail(Error::invalid_path);
                for (wchar_t ch : part) {
                    if (ch == L'.') break;
                    if (ch <= 127) device.push_back(static_cast<char>(ch));
                    else if (ch == 0x00b9) device.push_back('1');
                    else if (ch == 0x00b2) device.push_back('2');
                    else if (ch == 0x00b3) device.push_back('3');
                    else device.push_back('?');
                }
                // UNC server and share are namespace components, not files.
                if ((!unc || count >= 2) && reserved(device)) return fail(Error::invalid_path);
                ++count;
                if (end == std::wstring_view::npos) break;
                tail.remove_prefix(end + 1);
            }
            if (count < (unc ? 3u : 1u)) return fail(Error::invalid_path);
            return {};
        };
        std::wstring extended;
        if (value.starts_with(LR"(\\?\)")) {
            const auto tail = value.substr(4);
            const bool dos = drive(tail);
            if (!dos && !tail.starts_with(L"UNC\\")) return fail(Error::invalid_path);
            auto valid = components(tail.substr(dos ? 3 : 4), !dos);
            if (!valid) return fail(valid.error());
            return std::wstring(value);
        }
        if (value.starts_with(LR"(\\.\)")) return fail(Error::invalid_path);
        const bool dos = drive(value);
        if (!dos && !value.starts_with(LR"(\\)")) return fail(Error::invalid_path);
        auto valid = components(value.substr(dos ? 3 : 2), !dos);
        if (!valid) return fail(valid.error());
        if (dos) {
            extended = LR"(\\?\)";
            extended += value;
        } else {
            extended = LR"(\\?\UNC\)";
            extended += value.substr(2);
        }
        if (extended.size() >= 32767) return fail(Error::path_too_long);
        // Leave room for the temporary filename and directory operations.
        if (value.size() >= 240) return extended;
        return std::wstring(value);
    } catch (const std::bad_alloc&) {
        return fail(Error::out_of_memory);
    }
}

BackupNameRules ascii_backup_name_rules() noexcept { return {ascii_fit, ascii_key}; }

BackupOrganizationResult<BackupLocation> locate_score_backups(
    const fs::path& score, bool project_main_score, const fs::path& app_data_backups,
    std::string_view document_id) {
    try {
        if (!detail::valid_backup_identity(document_id)) return fail(Error::invalid_document);
        if (!normalized_absolute(score) || score.filename().empty()) return fail(Error::invalid_path);
#if defined(_WIN32)
        const auto prepared_score = io_path(score);
        if (!prepared_score) return fail(prepared_score.error());
#endif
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
            // Never choose a sibling folder of the score or a descendant of
            // the score FILE itself, even if the caller supplied a bad root.
            if (same_path(directory, parent) || same_path(directory.parent_path(), parent) ||
                path_prefix(score, directory)) return fail(Error::invalid_path);
        }
#if defined(_WIN32)
        const auto prepared_directory = io_path(directory);
        if (!prepared_directory) return fail(prepared_directory.error());
#endif
        return BackupLocation{std::move(directory), std::move(folder), std::move(extension), project_main_score};
    } catch (const std::bad_alloc&) {
        return fail(Error::out_of_memory);
    } catch (const std::system_error&) {
        return fail(Error::invalid_path);
    }
}

BackupOrganizationResult<void> ensure_backup_directory(const BackupLocation& location) {
    try {
        if (!valid_backup_directory(location.directory)) return fail(Error::invalid_path);
        auto prepared = io_path(location.directory);
        if (!prepared) return fail(prepared.error());
        const auto& directory = prepared.value();
        std::error_code ec;
        // Only create the backup leaf (project) or backup area + UUID
        // (external). The application-data base must already be established
        // by the caller; never rebuild a disconnected ancestor tree.
        const auto parent = directory.parent_path();
        if (location.within_project) {
            auto available = require_directory(parent);
            if (!available) return fail(available.error());
        } else {
            auto available = require_directory(parent.parent_path());
            if (!available) return fail(available.error());
            auto area = fs::symlink_status(parent, ec);
            if (missing(ec) || (!ec && area.type() == fs::file_type::not_found)) {
                ec.clear();
                fs::create_directory(parent, ec);
                if (ec) return fail(folder_error(ec));
            } else if (ec) {
                return fail(folder_error(ec));
            }
            available = require_directory(parent);
            if (!available) return fail(available.error());
        }
        auto status = fs::symlink_status(directory, ec);
        if (ec && !missing(ec)) return fail(folder_error(ec));
        if (fs::exists(status)) {
            if (!fs::is_directory(status)) return fail(Error::inaccessible_folder);
            return {};
        }
        ec.clear();
        fs::create_directory(directory, ec);
        if (ec) return fail(folder_error(ec));
        status = fs::symlink_status(directory, ec);
        if (ec) return fail(folder_error(ec));
        if (!fs::is_directory(status)) return fail(Error::inaccessible_folder);
        return {};
    } catch (const std::bad_alloc&) {
        return fail(Error::out_of_memory);
    } catch (const std::system_error& error) {
        return fail(folder_error(error.code()));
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
        const auto max_units = std::min<std::size_t>(100, 255 - suffix.size());
        const auto max_bytes = std::min<std::size_t>(150, 255 - suffix.size());
        auto prefix = rules.fit_derived(location.folder_name, max_units, max_bytes);
        if (!prefix) return fail(prefix.error());
        const auto& fitted = prefix.value();
        if (!safe_component(fitted) || fitted.front() == ' ' || fitted.front() == '.' ||
            fitted.front() == '~' || reserved(fitted) ||
            fitted.size() > max_bytes || utf16_units(fitted) > max_units)
            return fail(Error::invalid_name);
        if (!ascii(fitted)) {
            if (!rules.nfd_size) return fail(Error::unsupported_name);
            const auto nfd = rules.nfd_size(fitted);
            if (!nfd) return fail(nfd.error());
            if (nfd.value() == 0 || nfd.value() > max_bytes) return fail(Error::invalid_name);
        }
        auto name = std::move(prefix).value();
        name += suffix;
        return name;
    } catch (const std::bad_alloc&) {
        return fail(Error::out_of_memory);
    } catch (const std::system_error&) {
        return fail(Error::invalid_name);
    }
}

BackupOrganizationResult<BackupDestination> choose_backup_destination(
    const BackupLocation& location, const BackupNameRequest& request, BackupNameRules rules) {
    try {
        if (!valid_backup_directory(location.directory)) return fail(Error::invalid_path);
        if (!rules.name_key || request.first_number == 0) return fail(Error::invalid_name);
        auto prepared = io_path(location.directory);
        if (!prepared) return fail(prepared.error());
        const auto& directory = prepared.value();
        std::error_code ec;
        auto available = require_directory(directory.parent_path());
        if (!available) return fail(available.error());
        available = require_directory(directory);
        if (!available) return fail(available.error());
        fs::directory_iterator it(directory, ec), end;
        if (ec) return fail(folder_error(ec));
        std::unordered_set<std::string> occupied;
        std::size_t entry_count = 0;
        for (; it != end; it.increment(ec)) {
            if (ec) return fail(folder_error(ec));
            if (entry_count == std::numeric_limits<std::size_t>::max())
                return fail(Error::collision_exhausted);
            ++entry_count;
            std::string existing;
            try {
                existing = utf8(it->path().filename());
            } catch (const std::system_error&) {
                // Conversion reads the name only, not the filesystem. A
                // native name that cannot be represented in UTF-8 is unknown.
                continue;
            }
            if (!detail::valid_utf8(existing)) continue;
            auto key = rules.name_key(existing);
            if (!key) {
                // An unknown filename outside the current policy's domain
                // must not stop a backup (R-66). Other policy failures
                // remain errors, e.g. allocation failure.
                if (key.error() == Error::unsupported_name) continue;
                return fail(key.error());
            }
            if (!usable_name_key(key.value())) return fail(Error::invalid_name);
            occupied.emplace(std::move(key).value());
        }
        if (ec) return fail(folder_error(ec));
        auto number = request.first_number;
        for (std::size_t attempt = 0;; ++attempt) {
            auto name = make_backup_filename(location, request, number, rules);
            if (!name) return fail(name.error());
            auto key = rules.name_key(name.value());
            if (!key) return fail(key.error());
            if (!usable_name_key(key.value())) return fail(Error::invalid_name);
            if (!occupied.contains(key.value())) {
                auto destination = io_path(directory / from_utf8(name.value()));
                if (!destination) return fail(destination.error());
                // A skipped name may be a native case/normalization alias.
                // Check the actual candidate without following symlinks;
                // this also catches an intervening create. The writer must
                // still publish exclusively because this is not reservation.
                ec.clear();
                const auto status = fs::symlink_status(destination.value(), ec);
                if (ec && !missing(ec)) return fail(folder_error(ec));
                if (missing(ec) || (!ec && status.type() == fs::file_type::not_found)) {
                    // A disconnect must not appear to be a free destination.
                    available = require_directory(directory.parent_path());
                    if (!available) return fail(available.error());
                    available = require_directory(directory);
                    if (!available) return fail(available.error());
                    return BackupDestination{std::move(destination).value(), number};
                }
            }
            // Include skipped entries in the bound; allow a small number
            // of additional probes for names created during the scan.
            // Publication itself still requires the exclusive writer.
            constexpr std::size_t concurrent_probe_allowance = 32;
            if ((attempt >= entry_count && attempt - entry_count >= concurrent_probe_allowance) ||
                number == std::numeric_limits<std::uint32_t>::max())
                return fail(Error::collision_exhausted);
            ++number;
        }
    } catch (const std::bad_alloc&) {
        return fail(Error::out_of_memory);
    } catch (const std::system_error& error) {
        return fail(folder_error(error.code()));
    }
}

BackupOrganizationResult<std::uintmax_t> measure_backup_storage(const fs::path& directory) {
    try {
        if (!valid_backup_directory(directory)) return fail(Error::invalid_path);
        auto prepared = io_path(directory);
        if (!prepared) return fail(prepared.error());
        const auto& scan_dir = prepared.value();
        std::error_code ec;
        auto available = require_directory(scan_dir.parent_path());
        if (!available) return fail(available.error());
        const auto status = fs::symlink_status(scan_dir, ec);
        if (missing(ec) || (!ec && status.type() == fs::file_type::not_found)) {
            // A second check prevents a lost parent from being mistaken
            // for an empty backup directory after the first check.
            available = require_directory(scan_dir.parent_path());
            if (!available) return fail(available.error());
            return std::uintmax_t{0};
        }
        if (ec) return fail(folder_error(ec));
        if (!fs::is_directory(status)) return fail(Error::inaccessible_folder);
        fs::recursive_directory_iterator it(scan_dir, ec), end;
        if (ec) return fail(folder_error(ec));
        std::uintmax_t bytes = 0;
        for (; it != end; it.increment(ec)) {
            if (ec) return fail(folder_error(ec));
            const auto entry_status = it->symlink_status(ec);
            if (ec || entry_status.type() == fs::file_type::not_found)
                return fail(Error::inaccessible_folder);
            if (!fs::is_regular_file(entry_status)) continue;
            const auto size = it->file_size(ec);
            if (ec) return fail(folder_error(ec));
            const auto max = std::numeric_limits<std::uintmax_t>::max();
            bytes = size > max - bytes ? max : bytes + size;
        }
        if (ec) return fail(folder_error(ec));
        available = require_directory(scan_dir.parent_path());
        if (!available) return fail(available.error());
        available = require_directory(scan_dir);
        if (!available) return fail(available.error());
        return bytes;
    } catch (const std::bad_alloc&) {
        return fail(Error::out_of_memory);
    } catch (const std::system_error& error) {
        return fail(folder_error(error.code()));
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

BackupOrganizationResult<std::optional<BackupStorageNotice>> BackupStorageWarnings::observe(
    std::string_view project_id, const BackupOrganizationResult<std::uintmax_t>& measurement) {
    // Do not treat unavailable storage as zero or consume the one-shot
    // warning on a partial/failed measurement. Retry after reconnection.
    if (!measurement) return fail(measurement.error());
    return observe(project_id, measurement.value());
}

} // namespace jubelle::persistence
