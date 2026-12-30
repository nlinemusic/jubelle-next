// SPEC-010 T-26, R-63, R-64, R-66 and R-68.
#include "jubelle/persistence/backup_retention.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>

using namespace jubelle::persistence;
using namespace std::chrono;

namespace {
constexpr std::string_view id = "12345678-aaaa-bbbb-cccc-111111111111";
constexpr local_days today{year{2026}/December/30};
#define CHECK(expr) do { if (!(expr)) { std::cerr << "failure at " << __LINE__ << '\n'; std::exit(1); } } while (false)

Sha256 version(unsigned n) {
    Sha256 d{};
    d[0] = static_cast<std::byte>(n);
    return d;
}

void sixty_days() {
    std::vector<std::string> stamps;
    stamps.reserve(120);
    std::vector<BackupRecord> rows;
    for (int i = 0; i < 120; ++i) {
        const int d = i / 2;
        const int day = d % 30 + 1;
        stamps.push_back(std::string(d < 30 ? "2026-11-" : "2026-12-") +
                         (day < 10 ? "0" : "") + std::to_string(day) +
                         (i % 2 ? "T16:00:00Z" : "T10:00:00Z"));
        rows.push_back({id, stamps.back(), version(static_cast<unsigned>(i)),
                        today - days{59 - d}, true, true, i == 2});
    }
    std::reverse(rows.begin(), rows.end());
    auto p = plan_backups(id, rows, today, {}, version(119));
    CHECK(p && !p->copy_previous);
    std::vector<std::size_t> expected;
    for (std::size_t i = 120; i-- > 0;) {
        if (i < 10 || (i < 28 && i % 2 == 0) || i == 117) continue;
        expected.push_back(i);
    }
    CHECK(p->rotate == expected);
    CHECK(plan_backups(id, rows, today, {}, version(118))->copy_previous);
    CHECK(plan_backups(id, rows, today, {}, {}, {1, 0, true})->rotate.empty());
    CHECK(plan_backups(id, rows, today, {}, {}, {100, 365})->rotate.size() == 9);
}

void local_midnight() {
    // Same UTC date, different local days. The newest pinned copy
    // cannot displace the previous day's newest unpinned version.
    std::vector<BackupRecord> rows{
        {id, "2026-12-30T06:01:00Z", version(1), today, true, true, true},
        {id, "2026-12-30T05:59:00Z", version(2), today - days{1}, true, true, false},
        {id, "2026-12-30T05:58:00Z", version(3), today - days{1}, true, true, false}
    };
    auto p = plan_backups(id, rows, today, {}, version(1), {1, 2});
    CHECK(p && !p->copy_previous && p->rotate == std::vector<std::size_t>{2});
    // Unknown pin status defaults to protected. Even a later writer
    // stamp outside the selected document cannot affect de-duplication.
    rows.push_back({id, "2026-11-01T00:00:00Z", version(4), today - days{59}, true, true});
    rows.push_back({"12345678-aaaa-bbbb-cccc-222222222222", "2026-12-30T08:00:00Z",
                    version(5), today, true, true, false});
    p = plan_backups(id, rows, today, {}, version(5), {1, 2});
    CHECK(p && p->copy_previous && p->rotate == std::vector<std::size_t>{2});
}

void safety() {
    const auto old = today - days{30};
    std::vector<BackupRecord> rows{
        {id, "2026-11-30T00:00:00Z", version(1), old, true, true, false},
        {id, "2026-11-30T00:00:00.1Z", version(1), old, true, true, false},
        {id, "2026-11-30T00:00:00.100Z", version(2), old, true, true, false},
        {id, "2026-11-30T00:00:00.09Z", version(3), old, true, true, false}
    };
    const BackupPolicy one{1, 0};
    const std::vector<std::size_t> older{0, 3};
    auto p = plan_backups(id, rows, today, {}, version(2), one);
    CHECK(p && p->rotate == older && !p->copy_previous);
    rows[2].saved_at = "2026-12-30T00:00:00Z";
    rows[2].local_day = today;
    rows[3].pinned = true;
    auto unknown = rows[0];
    unknown.matches_backup_name = false;
    rows.push_back(unknown);
    unknown.matches_backup_name = true;
    unknown.verified = false;
    rows.push_back(unknown);
    unknown.verified = true;
    unknown.document_id = "12345678-aaaa-bbbb-cccc-222222222222";
    rows.push_back(unknown);
    unknown.document_id = id;
    unknown.saved_at = "2026-02-30T00:00:00Z";
    rows.push_back(unknown);

    const Sha256 needed[]{version(1), version(3)};
    p = plan_backups(id, rows, today, needed, {}, one);
    CHECK(p && !p->copy_previous && p->rotate == std::vector<std::size_t>{0});
    rows[1].verified = false;
    CHECK(plan_backups(id, rows, today, needed, {}, one)->rotate.empty());
    CHECK(plan_backups(id, {}, today, {}, version(1))->copy_previous);
    CHECK(!plan_backups("bad", rows, today, {}, {}));
    CHECK(!plan_backups(id, rows, today, {}, {}, {0, 0}));
    CHECK(!plan_backups(id, rows, today, {}, {}, {101, 0}));
    CHECK(!plan_backups(id, rows, today, {}, {}, {1, 366}));
}
} // namespace

int main() {
    sixty_days();
    safety();
    local_midnight();
}
