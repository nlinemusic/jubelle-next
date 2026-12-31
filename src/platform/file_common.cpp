// jubelle_platform: parts of the file interface that are the same on every OS:
// names, the test hook, the context check and the composed atomic save.
#include "jubelle/platform/file.h"
#include "file_internal.h"
#include "jubelle/platform/thread.h"

#include <algorithm>
#include <atomic>
#include <cstdio>

namespace jubelle::platform {
namespace {
std::atomic<FaultHook> g_hook{nullptr};
std::atomic<std::uint64_t> g_violations{0};

std::filesystem::path hidden_name(const std::filesystem::path& p, std::uint32_t random, const char* suffix) {
    char hex[16];
    std::snprintf(hex, sizeof hex, "%08x", static_cast<unsigned>(random));
    const std::string ext = p.extension().string(); // ".jnx" or empty
    std::string full = std::string(".~") + hex + ext + suffix;
    std::filesystem::path out = p.parent_path();
    out /= full;
    return out;
}
} // namespace

void set_fault_hook(FaultHook hook) noexcept { g_hook.store(hook); }
std::uint64_t contract_violation_count() noexcept { return g_violations.load(); }

namespace detail {
IoStatus fault(FaultPoint p) {
    FaultHook h = g_hook.load();
    return h ? h(p) : IoStatus::ok();
}

// SPEC-002-R-06: file calls on E are contract violations in Debug and Test builds.
bool on_forbidden_context() noexcept {
#if defined(JUBELLE_CHECK_LEVEL) && JUBELLE_CHECK_LEVEL >= 2
    if (current_context() == Context::E) {
        g_violations.fetch_add(1);
        return true;
    }
#endif
    return false;
}

IoStatus check_name_lengths(const std::filesystem::path& p) {
    // Native file calls stop at the first null, even when the path
    // object contains more characters. Never operate on that prefix.
    if (p.native().find(std::filesystem::path::value_type{}) != std::filesystem::path::string_type::npos)
        return IoError{IoErrc::invalid_name, 0};
    constexpr std::size_t kMaxName = 255; // wchar_t units on Windows, bytes elsewhere
    for (const auto& part : p.relative_path()) {
        if (part.native().size() > kMaxName) return IoError{IoErrc::path_too_long, 0};
    }
    return IoStatus::ok();
}
} // namespace detail

std::filesystem::path backup_name_for(const std::filesystem::path& p, std::uint32_t random) {
    return hidden_name(p, random, ".old");
}
std::filesystem::path temp_name_for(const std::filesystem::path& p, std::uint32_t random) {
    return hidden_name(p, random, ".tmp");
}

IoResult<FlushStrength> save_file_atomically(const std::filesystem::path& target,
                                             std::span<const std::byte> data, std::uint32_t random) {
    if (detail::on_forbidden_context()) return IoError{IoErrc::contract_violation, 0};
    if (auto n = detail::check_name_lengths(target); !n) return n.error();
    const auto temp = temp_name_for(target, random);
    // A first save must never expose the staging write at the final
    // name. Include ASCII case variants on case-insensitive volumes.
    const auto fold = [](auto c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; };
    const auto a = target.filename();
    const auto b = temp.filename();
    if (std::equal(a.native().begin(), a.native().end(), b.native().begin(), b.native().end(),
                   [&](auto left, auto right) { return fold(left) == fold(right); }))
        return IoError{IoErrc::already_exists, 0};
    bool created = false;
    auto written = detail::write_temp_with_faults(temp, data, created, &target);
    if (!written) {
        if (created) (void)remove_file(temp);
        return written.error();
    }
    if (auto f = detail::fault(FaultPoint::before_replace); !f) {
        (void)remove_file(temp);
        return f.error();
    }
    // SPEC-010-R-41/42: reject a short, extended or changed staging
    // file. Archive and model validation belong to the score layer.
    if (!detail::staged_matches(temp, data)) {
        (void)remove_file(temp);
        return IoError{IoErrc::io_error, 0};
    }
    ReplaceOptions opt;
    opt.backup = backup_name_for(target, random);
    opt.delete_backup = true;
    auto r = replace_file_durable(temp, target, opt);
    if (!r) (void)remove_file(temp); // old content (or new) is at target; the temp is surplus
    return r;
}

} // namespace jubelle::platform
