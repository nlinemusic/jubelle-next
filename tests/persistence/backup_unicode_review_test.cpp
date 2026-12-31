// SPEC-010-R-63/R-66: independent regressions for Claude review D1 and D2.
#include "jubelle/persistence/backup_organization.h"
#include "jubelle/persistence/backup_write.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <chrono>
#include <fstream>
#include <iterator>
#include <span>
#include <utility>
#include <limits>

namespace jubelle::persistence {
namespace {
namespace fs = std::filesystem;
using namespace std::chrono;
constexpr auto document = "00112233-4455-6677-8899-aabbccddeeff";
constexpr auto when = local_days{year{2026}/December/31} + hours{5} + minutes{34};
constexpr BackupNameRequest request{when, std::nullopt};

struct ScratchDirectory {
    fs::path path;
    ScratchDirectory() : path(fs::temp_directory_path() /
        ("jubelle-review-unicode-" + std::to_string(steady_clock::now().time_since_epoch().count()))) {
        REQUIRE(fs::create_directory(path));
    }
    ~ScratchDirectory() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

void write(const fs::path& path, std::string_view text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
    REQUIRE(file.good());
}

std::string read(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    REQUIRE(file.good());
    return {std::istreambuf_iterator<char>(file), {}};
}

std::string utf8(const fs::path& path) {
    const auto name = path.u8string();
    return {reinterpret_cast<const char*>(name.data()), name.size()};
}

struct SyntheticArchive {
    std::string bytes;
    Sha256 digest;
};

SyntheticArchive archive() {
    NativeManifest manifest;
    manifest.document_id = document;
    manifest.writer = {"1.0.0", {1, 0}, "2026-12-31T11:34:00Z"};
    const std::string payload = "{\"text\":\"D1/D2 synthetic score\"}";
    auto bytes = std::as_bytes(std::span(payload));
    const NativePartView parts[] = {{"score/score.json", bytes}};
    auto part = make_part_record("score/score.json", "score", "json", true, bytes);
    REQUIRE(part);
    manifest.parts.push_back(part.value());
    auto digest = compute_content_digest(manifest.parts);
    REQUIRE(digest);
    manifest.content_digest = digest.value();
    auto serialized = write_native_archive(manifest, parts, 1000000);
    REQUIRE(serialized);
    return {serialized.value(), digest.value()};
}

BackupOrganizationResult<std::string> failed_key(std::string_view) {
    return core::Unexpected(BackupOrganizationError::out_of_memory);
}

// Model an intervening publication exactly while the candidate key is
// computed. This forces the native check, not just case-key enumeration.
fs::path race_destination;
bool race_created = false;
BackupOrganizationResult<std::string> racing_key(std::string_view name) {
    if (!race_created && name == utf8(race_destination.filename())) {
        write(race_destination, "racing backup");
        race_created = true;
    }
    return ascii_backup_name_rules().name_key(name);
}
} // namespace

TEST_CASE("SPEC-010-R-66 D1 unknown Unicode and native names do not block backups", "[backup][review]") {
    ScratchDirectory temp;
    auto folder = temp.path / "Project";
    REQUIRE(fs::create_directory(folder));
    auto location = locate_score_backups(folder / "Score.jnx", true, {}, document);
    REQUIRE(location);
    REQUIRE(ensure_backup_directory(location.value()));
    const auto unrelated = location->directory / fs::path(u8"Caf\u00e9 notes.txt");
    const auto unknown_dir = location->directory / fs::path(u8"\u65e5\u672c\u8a9e");
    write(unrelated, "leave this alone");
    REQUIRE(fs::create_directory(unknown_dir));
    write(unknown_dir / "child.txt", "leave directory alone");
#if !defined(_WIN32) && !defined(__APPLE__)
    const auto invalid_utf8 = location->directory / fs::path(std::string("raw-\xff.txt"));
    write(invalid_utf8, "unknown bytes");
#endif
    auto chosen = choose_backup_destination(location.value(), request);
    REQUIRE(chosen);
    CHECK(chosen->number == 1);
    const auto score = archive();
    REQUIRE(write_score_backup(chosen->path, score.bytes, document, score.digest, 1));
    CHECK(read(chosen->path) == score.bytes);

    // Case-key collision remains honored despite unknown siblings.
    auto next = choose_backup_destination(location.value(), request);
    REQUIRE(next);
    CHECK(next->number == 2);
    CHECK(read(unrelated) == "leave this alone");
    CHECK(read(unknown_dir / "child.txt") == "leave directory alone");
#if !defined(_WIN32) && !defined(__APPLE__)
    CHECK(read(invalid_utf8) == "unknown bytes");
#endif
    const BackupNameRules failing{ascii_backup_name_rules().fit_derived, failed_key};
    auto error = choose_backup_destination(location.value(), request, failing);
    REQUIRE_FALSE(error);
    CHECK(error.error() == BackupOrganizationError::out_of_memory);
}

TEST_CASE("SPEC-010-R-63 D2 non-ASCII project folders receive bounded fallback backup names", "[backup][review]") {
    ScratchDirectory temp;
    const auto score = archive();
    // Digest expectations independently calculated from the literal UTF-8
    // spellings. Normalization and preservation of the original spelling
    // remain a shared Unicode service task.
    const std::array<std::pair<const char8_t*, std::string_view>, 4> names{{
        {u8"F\u00fcr Elise", "5ef0dad42fecf44a"},
        {u8"Caf\u00e9", "73473dcc12b76308"},
        {u8"\u0395\u03bb\u03bb\u03b7\u03bd\u03b9\u03ba\u03ac", "25d77ab928cd7341"},
        {u8"\u65e5\u672c\u8a9e", "77710aedc74ecfa3"}
    }};
    std::uint32_t nonce = 1;
    for (const auto& [name, hash] : names) {
        auto folder = temp.path / fs::path(name);
        CAPTURE(utf8(folder.filename()));
        REQUIRE(fs::create_directory(folder));
        auto location = locate_score_backups(folder / "Score.jnx", true, {}, document);
        REQUIRE(location);
        CHECK(location->folder_name == utf8(folder.filename()));
        REQUIRE(ensure_backup_directory(location.value()));
        auto chosen = choose_backup_destination(location.value(), request);
        REQUIRE(chosen);
        const auto expected = "Backup-" + std::string(hash) + " 2026-12-31 05-34-00.jnx";
        CHECK(utf8(chosen->path.filename()) == expected);
        REQUIRE(write_score_backup(chosen->path, score.bytes, document, score.digest, nonce++));
        CHECK(read(chosen->path) == score.bytes);

        auto next = choose_backup_destination(location.value(), request);
        REQUIRE(next);
        CHECK(next->number == 2);
        CHECK(utf8(next->path.filename()) ==
              "Backup-" + std::string(hash) + " 2026-12-31 05-34-00 (2).jnx");
        CHECK(read(chosen->path) == score.bytes);
        auto pinned = make_backup_filename(location.value(), {when, "before restore"}, 3);
        REQUIRE(pinned);
        CHECK(pinned->ends_with(" (3) (before restore).jnx"));
        const auto short_name = ascii_backup_name_rules().fit_derived(location->folder_name, 8, 8);
        REQUIRE(short_name);
        CHECK(*short_name == "B-" + std::string(hash.substr(0, 6)));
    }
}

TEST_CASE("SPEC-010-R-63 D1 native candidate collision retries without overwriting", "[backup][review]") {
    ScratchDirectory temp;
    const BackupLocation location{temp.path, "Project", ".jnx", true};
    auto filename = make_backup_filename(location, request, 1);
    REQUIRE(filename);
    race_destination = temp.path / filename.value();
    race_created = false;
    const BackupNameRules policy{ascii_backup_name_rules().fit_derived, racing_key};
    auto chosen = choose_backup_destination(location, request, policy);
    REQUIRE(chosen);
    REQUIRE(race_created);
    CHECK(chosen->number == 2);
    CHECK(read(race_destination) == "racing backup");
    CHECK_FALSE(fs::exists(chosen->path));
}
} // namespace jubelle::persistence
