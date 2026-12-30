#include "jubelle/persistence/backup_retention.h"
#include "manifest_internal.h"

#include <algorithm>
#include <new>
#include <set>

namespace jubelle::persistence {
namespace {
// Validated UTC stamps share a fixed seconds prefix. Trim fractional
// trailing zeroes so .1Z, .10Z and .100Z compare as the same instant.
std::string_view time_key(std::string_view stamp) noexcept {
    stamp.remove_suffix(1);
    while (stamp.size() > 19 && stamp.back() == '0') stamp.remove_suffix(1);
    if (stamp.back() == '.') stamp.remove_suffix(1);
    return stamp;
}
} // namespace

core::Result<BackupPlan, BackupError> plan_backups(
    std::string_view document_id, std::span<const BackupRecord> records,
    std::chrono::local_days today, std::span<const Sha256> recovery,
    std::optional<Sha256> previous, BackupPolicy policy) try {
    if (!detail::valid_backup_identity(document_id))
        return core::Unexpected(BackupError::invalid_document);
    if (policy.recent < 1 || policy.recent > 100 || policy.days > 365)
        return core::Unexpected(BackupError::invalid_policy);

    struct Entry {
        std::size_t index;
        std::string_view time;
    };
    std::vector<Entry> ordered;
    for (std::size_t i = 0; i < records.size(); ++i) {
        const auto& file = records[i];
        if (file.verified && file.matches_backup_name && file.document_id == document_id &&
            detail::valid_writer_stamp(file.saved_at))
            ordered.push_back({i, time_key(file.saved_at)});
    }
    std::sort(ordered.begin(), ordered.end(), [](Entry a, Entry b) {
        return a.time != b.time ? a.time > b.time : a.index < b.index;
    });

    BackupPlan plan;
    plan.copy_previous = previous.has_value();
    if (previous) {
        for (auto item : ordered) {
            if (item.time != ordered.front().time) break;
            if (records[item.index].digest == *previous) plan.copy_previous = false;
        }
    }
    if (policy.keep_all || ordered.size() <= policy.recent) return plan;

    // [confirm] Count pinned copies in the chronological windows. Include
    // today and retain all ties at a cutoff rather than guess their order.
    const auto cutoff = ordered[policy.recent - 1].time;
    std::vector<std::string_view> daily(policy.days);
    std::set<Sha256> needed(recovery.begin(), recovery.end());
    // A pinned verified copy is already a durable keeper for its digest.
    for (auto item : ordered) {
        const auto& file = records[item.index];
        if (file.pinned) needed.erase(file.digest);
    }
    for (auto item : ordered) {
        const auto& file = records[item.index];
        bool keep = file.pinned || item.time >= cutoff || file.local_day > today;
        if (file.local_day <= today && policy.days != 0) {
            const auto age = static_cast<std::uint64_t>(today.time_since_epoch().count()) -
                             static_cast<std::uint64_t>(file.local_day.time_since_epoch().count());
            if (age < daily.size()) {
                auto& latest = daily[static_cast<std::size_t>(age)];
                if (latest.empty()) latest = item.time;
                if (item.time == latest) keep = true;
            }
        }
        // Reserve one survivor before considering older duplicates. Two
        // candidates must never serve as each other's only recovery copy.
        if (needed.erase(file.digest)) keep = true;
        if (!keep) plan.rotate.push_back(item.index);
    }
    std::reverse(plan.rotate.begin(), plan.rotate.end());
    return plan;
} catch (const std::bad_alloc&) {
    return core::Unexpected(BackupError::out_of_memory);
}
} // namespace jubelle::persistence
