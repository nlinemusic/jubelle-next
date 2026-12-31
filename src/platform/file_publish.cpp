// SPEC-010-R-64, R-117. New files only. No replace-on-collision fallback.
#include "file_internal.h"

#include <algorithm>
#include <array>
#include <fstream>

namespace jubelle::platform {
namespace {
struct PendingFile {
    std::filesystem::path path;
    bool owned = false;
    ~PendingFile() {
        if (owned) (void)remove_file(path);
    }
};

} // namespace

// Compare every byte of the staged file without allocating a second score.
bool detail::staged_matches(const std::filesystem::path& path, std::span<const std::byte> expected) {
    // Matching bytes alone do not identify an independent score file.
    // Reject visible substitutions before opening (including pipes).
    // This does not lock the directory against a later rename.
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(path, ec);
    if (ec || !std::filesystem::is_regular_file(status)) return false;
    const auto links = std::filesystem::hard_link_count(path, ec);
    if (ec || links != 1) return false;

    std::ifstream input(path, std::ios::binary);
    if (!input) return false;
    std::array<std::byte, 16384> block;
    while (!expected.empty()) {
        const auto n = std::min(expected.size(), block.size());
        if (!input.read(reinterpret_cast<char*>(block.data()), static_cast<std::streamsize>(n)))
            return false;
        if (!std::equal(expected.begin(), expected.begin() + static_cast<std::ptrdiff_t>(n), block.begin()))
            return false;
        expected = expected.subspan(n);
    }
    return input.peek() == std::char_traits<char>::eof() && input.eof() && !input.bad();
}

IoResult<FlushStrength> create_verified_file(const std::filesystem::path& target,
                                              std::span<const std::byte> data, std::uint32_t nonce) {
    if (detail::on_forbidden_context()) return IoError{IoErrc::contract_violation, 0};
    if (target.filename().empty() || target.native().find(std::filesystem::path::value_type{}) !=
        std::filesystem::path::string_type::npos) return IoError{IoErrc::invalid_name, 0};
    if (auto n = detail::check_name_lengths(target); !n) return n.error();
    auto parent = target.parent_path();
    if (parent.empty()) parent = ".";
    PendingFile temp{temp_name_for(parent / "stage.backup", nonce)};
    if (temp.path == target) return IoError{IoErrc::invalid_name, 0};
    auto written = detail::write_temp_with_faults(temp.path, data, temp.owned);
    if (!written) return written.error();
    if (auto f = detail::fault(FaultPoint::before_replace); !f) return f.error();
    if (!detail::staged_matches(temp.path, data)) return IoError{IoErrc::io_error, 0};
    if (auto status = detail::publish_new(temp.path, target); !status) return status.error();
    temp.owned = false;
    if (auto f = detail::fault(FaultPoint::after_replace); !f) return f.error();
    auto strength = written.value();
#ifdef _WIN32
    auto file = flush_file(target);
    if (!file) return file.error();
    strength = std::max(strength, file.value());
#endif
    if (auto f = detail::fault(FaultPoint::after_file_flush); !f) return f.error();
    auto folder = flush_directory(parent);
    if (!folder) return folder.error();
    if (auto f = detail::fault(FaultPoint::after_dir_flush); !f) return f.error();
    return std::max(strength, folder.value());
}
} // namespace jubelle::platform
