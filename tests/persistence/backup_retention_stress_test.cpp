// Existing backup planner exercised as a black box, no planner changes.
// SPEC-010-R-63 ordering, R-66 retention and T-26. The oracle is based on
// independently generated chronological ordinals, not the planner's sort.
#include "jubelle/persistence/backup_retention.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <random>
#include <unordered_set>

using namespace jubelle::persistence;
using namespace std::chrono;
namespace {
#define CHECK(expr) do { if (!(expr)) { std::cerr << "failure at " << __LINE__ << '\n'; std::exit(1); } } while (false)

constexpr auto document = "00112233-4455-6677-8899-aabbccddeeff";
constexpr auto other = "00112233-4455-6677-8899-aabbccddee00";
constexpr local_days today{year{2026}/December/30};
constexpr std::size_t total = 200'000;

Sha256 digest(unsigned id) {
    Sha256 value{};
    for (unsigned i = 0; i < 4; ++i) value[i] = static_cast<std::byte>((id >> (8u * i)) & 0xffu);
    return value;
}
std::string stamp(sys_seconds time) {
    const auto day = floor<days>(time);
    const year_month_day date{day};
    const hh_mm_ss clock{time - day};
    char raw[32]{};
    const int count = std::snprintf(raw, sizeof(raw), "%04d-%02u-%02uT%02d:%02d:%02dZ",
        static_cast<int>(date.year()), static_cast<unsigned>(date.month()), static_cast<unsigned>(date.day()),
        static_cast<int>(clock.hours().count()), static_cast<int>(clock.minutes().count()),
        static_cast<int>(clock.seconds().count()));
    CHECK(count == 20);
    return raw;
}

struct Generated {
    std::string stamp;
    unsigned version;
    local_days day;
    bool belongs;
    bool recognized;
    bool intact;
    bool valid_stamp;
    bool pinned;

    bool eligible() const { return belongs && recognized && intact && valid_stamp; }
};
std::vector<Generated> generate() {
    std::vector<Generated> items;
    items.reserve(total);
    const sys_seconds end = sys_days{year{2027}/January/1} + hours{12};
    const auto start = end - minutes{static_cast<minutes::rep>(total - 1) * 10};
    for (std::size_t n = 0; n < total; ++n) {
        const auto instant = start + minutes{static_cast<minutes::rep>(n) * 10};
        const auto wall = local_seconds{instant.time_since_epoch() - hours{6}};
        const bool valid = n % 43 != 0;
        items.push_back({valid ? stamp(instant) : "2026-02-30T00:00:00Z",
                         static_cast<unsigned>(n % 4096), floor<days>(wall),
                         n % 31 != 0, n % 37 != 0, n % 41 != 0, valid, n % 113 == 0});
    }
    return items;
}

std::vector<std::size_t> expected_rotation(const std::vector<Generated>& ordered,
    const std::vector<std::size_t>& shuffled_position, BackupPolicy policy,
    const std::unordered_set<unsigned>& recovery) {
    if (policy.keep_all) return {};
    std::vector<bool> keep(ordered.size(), false);
    std::unordered_set<unsigned> pinned_digests;
    for (std::size_t i = 0; i < ordered.size(); ++i) {
        if (ordered[i].eligible() && ordered[i].pinned) {
            keep[i] = true;
            pinned_digests.insert(ordered[i].version);
        }
    }
    // For each eligible chronological ordinal, independently determine the
    // top-N cutoff and most recent version for each local calendar day.
    unsigned recent = 0;
    std::vector<bool> days_seen(policy.days, false);
    auto remaining_recovery = recovery;
    for (auto version : pinned_digests) remaining_recovery.erase(version);
    for (std::size_t i = ordered.size(); i-- > 0;) {
        const auto& item = ordered[i];
        if (!item.eligible()) continue;
        if (recent < policy.recent) { ++recent; keep[i] = true; }
        if (item.day > today) keep[i] = true;
        else {
            const auto age = (today - item.day).count();
            if (age >= 0 && age < static_cast<days::rep>(policy.days) &&
                !days_seen[static_cast<std::size_t>(age)]) {
                days_seen[static_cast<std::size_t>(age)] = true;
                keep[i] = true;
            }
        }
        if (remaining_recovery.erase(item.version)) keep[i] = true;
    }
    std::vector<std::size_t> expected;
    for (std::size_t i = 0; i < ordered.size(); ++i) {
        if (ordered[i].eligible() && !keep[i]) expected.push_back(shuffled_position[i]);
    }
    return expected;
}
void large_history() {
    const auto ordered = generate();
    std::vector<std::size_t> permutation(total);
    std::iota(permutation.begin(), permutation.end(), std::size_t{0});
    std::mt19937 gen(0x41063u);
    std::shuffle(permutation.begin(), permutation.end(), gen);
    std::vector<std::size_t> position(total);
    std::vector<BackupRecord> records;
    records.reserve(total);
    for (std::size_t i = 0; i < permutation.size(); ++i) {
        const auto ordinal = permutation[i];
        const auto& item = ordered[ordinal];
        position[ordinal] = i;
        records.push_back({item.belongs ? document : other, item.stamp, digest(item.version),
                           item.day, item.recognized, item.intact, item.pinned});
    }
    std::unordered_set<unsigned> recovery_ids;
    std::vector<Sha256> recovery;
    for (unsigned n = 0; n < 500; ++n) {
        const unsigned version = (n * 71u + 11u) % 4096u;
        recovery_ids.insert(version);
        recovery.push_back(digest(version));
    }

    auto new_index = ordered.size() - 1;
    while (!ordered[new_index].eligible()) --new_index;
    const auto newest = digest(ordered[new_index].version);
    constexpr BackupPolicy policies[]{
        {10, 14}, {1, 0}, {100, 365}, {3, 1}, {1, 0, true}
    };
    for (const auto policy : policies) {
        const auto result = plan_backups(document, records, today, recovery, newest, policy);
        CHECK(result && !result->copy_previous);
        const auto expected = expected_rotation(ordered, position, policy, recovery_ids);
        CHECK(result->rotate == expected);
        const auto unmatched = plan_backups(document, records, today, recovery, digest(65535), policy);
        CHECK(unmatched && unmatched->copy_previous && unmatched->rotate == expected);
        // Independently verify no ineligible or pinned record is scheduled,
        // and each recovery digest represented in eligible rows survives.
        std::vector<bool> rotating(total, false);
        for (auto i : result->rotate) {
            CHECK(i < total && !rotating[i]);
            rotating[i] = true;
            CHECK(ordered[permutation[i]].eligible() && !ordered[permutation[i]].pinned);
        }
        std::unordered_set<unsigned> available, surviving;
        for (std::size_t i = 0; i < total; ++i) {
            const auto& row = ordered[permutation[i]];
            if (!row.eligible() || !recovery_ids.contains(row.version)) continue;
            available.insert(row.version);
            if (!rotating[i]) surviving.insert(row.version);
        }
        CHECK(available == surviving);
    }
    std::cout << "Retention: " << total << " shuffled backups, five policies, 500 recovery digests\n";
}
void large_recovery_set() {
    // Many independently protected versions, not just recurring digests.
    // Input reversed to prove rotation order is stamp-based. Unknown files
    // and another document's verified backup must never rotate or satisfy
    // this project's recovery protection.
    constexpr unsigned count = 60'000;
    std::vector<BackupRecord> rows;
    std::vector<Sha256> recovery;
    std::vector<std::size_t> expected;
    rows.reserve(count + 1);
    std::vector<std::string> stamps;
    stamps.reserve(count + 1); // BackupRecord borrows immutable stamp storage.
    const auto start = sys_days{year{2026}/December/20};
    for (unsigned n = count; n-- > 0;) {
        const auto instant = start + seconds{n};
        const bool pinned = n % 997 == 0;
        const bool recognized = n % 991 != 0;
        stamps.push_back(stamp(instant));
        rows.push_back({document, stamps.back(), digest(n), today - days{10},
                        recognized, true, pinned});
        if (n % 2 == 0) {
            recovery.push_back(digest(n));
            if (n % 100 == 0) recovery.push_back(digest(n)); // repeated references
        }
        if (n != count - 1 && n % 2 != 0 && !pinned && recognized)
            expected.push_back(rows.size() - 1);
    }
    stamps.push_back(stamp(start + seconds{count}));
    rows.push_back({other, stamps.back(), digest(2), today,
                    true, true, false});
    std::reverse(expected.begin(), expected.end());
    const auto result = plan_backups(document, rows, today, recovery, digest(count - 1), {1, 0});
    CHECK(result && !result->copy_previous && result->rotate == expected);
    std::cout << "Retention: " << count << " unique versions, " << recovery.size()
              << " recovery references, reversed history and another document\n";
}
void ties() {
    constexpr std::size_t count = 4000;
    std::vector<BackupRecord> rows;
    rows.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        // All newest stamps have equivalent fractional seconds. No arbitrary
        // choice within a tie, regardless of row order or digest.
        const auto saved = i % 2 == 0 ? "2026-12-30T00:00:00.1Z" : "2026-12-30T00:00:00.100Z";
        rows.push_back({document, saved, digest(static_cast<unsigned>(i)), today, true, true, false});
    }
    const auto result = plan_backups(document, rows, today, {}, digest(3999), {1, 0});
    CHECK(result && !result->copy_previous && result->rotate.empty());
}
} // namespace

int main() {
    large_history();
    large_recovery_set();
    ties();
}
