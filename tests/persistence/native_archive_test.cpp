#include "jubelle/persistence/native_archive.h"

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

using namespace jubelle::persistence;

namespace {
#define CHECK(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); std::abort(); \
} } while (false)

ArchiveEntry entry(std::string_view name, std::uint64_t offset, std::uint64_t packed,
                   std::uint64_t size, std::uint16_t method = 8) {
    const ArchiveHeader header{name, packed, size, 0, method, 0x800, 33, 0, 20};
    return {header, header, offset, 0, 0, 0, 0};
}

void rejects(NativeDirectory d, ArchiveError expected) {
    auto result = preflight_native_archive(d);
    CHECK(!result && result.error() == expected);
}
} // namespace

int main() {
    using E = ArchiveError;
    // SPEC-010-R-06/R-09/R-58: physical order differs from directory order.
    const auto mime = entry("mimetype", 0, native_mime_type.size(), native_mime_type.size(), 0);
    const auto manifest = entry(manifest_name, 500, 10, 20);
    auto score = entry("score/score.json", 38 + native_mime_type.size(), 10, 20);
    score.local_extra_bytes = 8;
    score.central_extra_bytes = 9;
    std::vector<ArchiveEntry> entries{manifest, mime, score};
    NativeDirectory d{entries, 558, 3, false, native_mime_type};
    auto valid = preflight_native_archive(d);
    CHECK(valid && valid.value() == 0);
    // Ordered fast path, including rejection of overlapping physical
    // payloads and the fallback for reserved or case-folded duplicates.
    {
        std::vector<ArchiveEntry> sorted{mime, score, entry("z", 200, 1, 1), manifest};
        NativeDirectory normal{sorted, 558, 4, false, native_mime_type};
        auto result = preflight_native_archive(normal);
        CHECK(result && result.value() == 3);
        sorted[2].local_offset = score.local_offset + 1;
        rejects(normal, E::invalid_extent);
        sorted[2] = entry("SCORE/score.json", 200, 1, 1);
        rejects(normal, E::duplicate_name);
        sorted[2] = entry("mimetype", 200, 1, 1);
        rejects(normal, E::duplicate_name);
        sorted[2] = entry(manifest_name, 200, 1, 1);
        rejects(normal, E::duplicate_name);
        sorted[2] = entry("a", 200, 1, 1);
        CHECK(preflight_native_archive(normal));
        sorted[2] = entry("z", 200, 1, 1);
        normal.require_contiguous = true;
        rejects(normal, E::invalid_extent);
    }
    d.mime_bytes = "other";
    rejects(d, E::invalid_mimetype);
    d.mime_bytes = native_mime_type;
    entries[1].central_extra_bytes = 1;
    rejects(d, E::invalid_mimetype);
    entries[1] = mime;
    entries[0] = entry("other", 500, 10, 20);
    rejects(d, E::invalid_manifest_entry);
    entries[0] = manifest;

    // SPEC-010-R-07/R-08: foreign entries also pass the structural gate.
    d.multi_disk = true;
    rejects(d, E::invalid_directory);
    d.multi_disk = false;
    for (auto flags : {0, 0x801, 0x808, 0x840}) {
        entries[2].local.flags = entries[2].central.flags = static_cast<std::uint16_t>(flags);
        rejects(d, E::unsupported_entry);
    }
    entries[2] = entry("a", 100, 10, 20, 9);
    rejects(d, E::unsupported_entry);
    entries[2] = entry("a", 100, 10, 20, 0);
    rejects(d, E::invalid_extent);
    entries[2] = score;
    entries[2].central.crc32++;
    rejects(d, E::inconsistent_headers);
    entries[2] = score;
    entries[2].local.name = "b";
    rejects(d, E::inconsistent_headers);
    for (auto name : {"", "/a", "a/../b", "a//b", "a/", "C:a", "a\\b", "x\ny"}) {
        entries[2] = entry(name, 100, 1, 1);
        rejects(d, E::invalid_name);
    }
    entries[2] = entry("x", 100, 1, 1);
    entries[2].external_attributes = 1;
    rejects(d, E::unsupported_entry);
    entries[2] = score;
    entries[2].central.size++;
    rejects(d, E::inconsistent_headers);
    entries[2] = manifest;
    rejects(d, E::duplicate_name);
    entries[2] = score;
    entries.push_back(entry("SCORE/score.json", 200, 1, 1));
    d.entries = entries;
    d.declared_count = entries.size();
    rejects(d, E::duplicate_name);
    constexpr auto huge = std::numeric_limits<std::uint64_t>::max();
    entries[3] = entry("x", huge, 1, 1);
    rejects(d, E::invalid_extent);
    entries[3] = entry("x", 200, huge, 1);
    rejects(d, E::invalid_extent);
    entries[3] = entry("x", 200, 269, 1);
    CHECK(preflight_native_archive(d));
    entries[3].local_extra_bytes++;
    rejects(d, E::invalid_extent);
    entries[3] = entry("x", 200, 1, 1);
    --d.directory_offset;
    rejects(d, E::invalid_extent);
    d.declared_count = 200001;
    rejects(d, E::limit_exceeded);
    d.declared_count = 3;
    rejects(d, E::invalid_directory);

    // SPEC-010-R-08: inclusive ratio, per-entry and aggregate boundaries.
    entries[3] = entry("x", 200, 1, 1U << 20);
    entries[0] = entry(manifest_name, 10000000, 10, 20);
    d = {entries, 11000000, entries.size(), false, native_mime_type};
    CHECK(preflight_native_archive(d));
    entries[3] = entry("x", 200, 1100, 1100000);
    CHECK(preflight_native_archive(d));
    entries[3] = entry("x", 200, 1100, 1100001);
    rejects(d, E::limit_exceeded);
    entries[3] = entry("x", 200, 2000000, max_part_bytes + 1);
    rejects(d, E::limit_exceeded);
    entries[3] = entry("x", 200, 2000000, max_part_bytes);
    entries.push_back(entry("y", 2100000, 2000000, max_part_bytes));
    entries.push_back(entry("z", 4200000, 2000000, max_part_bytes));
    const auto rest = max_part_bytes - mime.local.size - score.local.size - manifest.local.size;
    entries.push_back(entry("w", 6300000, 2000000, rest));
    d.entries = entries;
    d.declared_count = entries.size();
    CHECK(preflight_native_archive(d));
    entries.back() = entry("w", 6300000, 2000000, rest + 1);
    rejects(d, E::limit_exceeded);
}
