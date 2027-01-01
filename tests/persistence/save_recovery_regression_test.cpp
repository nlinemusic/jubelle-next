// Independent synthetic archive/save recovery regressions (SPEC-010).
#include "jubelle/persistence/backup_write.h"
#include "jubelle/persistence/native_archive.h"
#include "../platform/test_support.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#endif

namespace io = jubelle::platform;
namespace fs = std::filesystem;
using namespace jubelle::persistence;
namespace {
using F = io::FaultPoint;
constexpr std::array points{F::temp_created, F::temp_half_written, F::temp_written,
    F::temp_flushed, F::before_replace, F::after_replace, F::after_file_flush,
    F::after_dir_flush};
bool published(F point) {
    return point == F::after_replace || point == F::after_file_flush ||
        point == F::after_dir_flush;
}
struct Score {
    NativeManifest manifest;
    std::string payload;
    std::string archive;
    explicit Score(char filler) : payload("{\"text\":\"" + std::string(90000, filler) + "\"}") {
        manifest.document_id = "00112233-4455-6677-8899-aabbccddeeff";
        manifest.writer = {"1.0.0", {1, 0}, "2026-12-31T00:00:00Z"};
        const auto bytes = std::as_bytes(std::span(payload));
        manifest.parts.push_back(make_part_record("score/score.json", "score", "json", true, bytes).value());
        manifest.content_digest = compute_content_digest(manifest.parts).value();
        const NativePartView parts[] = {{"score/score.json", bytes}};
        archive = write_native_archive(manifest, parts, 1000000).value();
    }
    void verify(const fs::path& path) const {
        const auto stored = io::read_file(path);
        REQUIRE(stored);
        const auto text = io::testing::string_of(stored.value());
        CHECK(text == archive);
        const auto loaded = load_native_payloads(text);
        REQUIRE(loaded);
        CHECK(loaded->integrity == PartIntegrity::intact);
        CHECK(loaded->report.manifest.content_digest == manifest.content_digest);
        REQUIRE(loaded->parts.size() == 1);
        CHECK(loaded->parts[0] == payload);
    }
    auto save(const fs::path& path, std::uint32_t nonce) const {
        return io::save_file_atomically(path, std::as_bytes(std::span(archive)), nonce);
    }
    auto backup(const fs::path& path, std::uint32_t nonce) const {
        return write_score_backup(path, archive, manifest.document_id, manifest.content_digest, nonce);
    }
};
F stopped;
io::IoStatus inject(F point) {
    return point == stopped ? io::IoStatus(io::IoError{io::IoErrc::disk_full, 0}) : io::IoStatus::ok();
}
struct ClearHook {
    ~ClearHook() { io::set_fault_hook(nullptr); }
};
#ifndef _WIN32
io::IoStatus kill_at(F point) {
    if (point == stopped) ::raise(SIGKILL);
    return io::IoStatus::ok();
}
template<class Action>
void crash(F point, Action action) {
    const auto pid = ::fork();
    REQUIRE(pid >= 0);
    if (pid == 0) {
        stopped = point;
        io::set_fault_hook(kill_at);
        action();
        ::_exit(1);
    }
    int status = 0;
    REQUIRE(::waitpid(pid, &status, 0) == pid);
    REQUIRE(WIFSIGNALED(status));
    REQUIRE(WTERMSIG(status) == SIGKILL);
}
#endif
} // namespace

TEST_CASE("SPEC-010-R-41 R-43 R-64 R-117 verified previous score survives all replacement failures",
          "[persistence][recovery]") {
    const Score prior('a'), next('b');
    for (auto point : points) {
        CAPTURE(static_cast<int>(point));
        io::testing::TempDir dir;
        const auto score = dir.path() / "Song.jnx";
        const auto backup = dir.path() / "Song-backup.jnx";
        REQUIRE(prior.save(score, 10));
        REQUIRE(prior.backup(backup, 11));
        stopped = point;
        {
            ClearHook clear;
            io::set_fault_hook(inject);
            const auto result = next.save(score, 12);
            REQUIRE_FALSE(result);
            CHECK(result.error().code == io::IoErrc::disk_full);
        }
        prior.verify(backup);
        (published(point) ? next : prior).verify(score);
        REQUIRE(next.save(score, 13));
        next.verify(score);
        prior.verify(backup);
        CHECK_FALSE(fs::exists(io::temp_name_for(score, 12)));
    }
}

#ifndef _WIN32
TEST_CASE("SPEC-010-R-43 R-53 R-64 process death and fresh-nonce retry preserve complete archives",
          "[persistence][recovery][crash]") {
    const Score prior('q'), next('z');
    for (auto point : points) {
        CAPTURE(static_cast<int>(point));
        io::testing::TempDir dir;
        const auto score = dir.path() / "Song.jnx";
        const auto backup = dir.path() / "Song-backup.jnx";
        REQUIRE(prior.save(score, 20));
        crash(point, [&] { (void)prior.backup(backup, 21); });
        prior.verify(score);
        const auto backup_stage = io::temp_name_for(dir.path() / "stage.backup", 21);
        if (published(point)) {
            prior.verify(backup);
            REQUIRE_FALSE(next.backup(backup, 22));
            prior.verify(backup);
        } else {
            CHECK_FALSE(fs::exists(backup));
            REQUIRE(fs::exists(backup_stage));
            const auto residual = io::read_file(backup_stage);
            REQUIRE(residual);
            REQUIRE_FALSE(prior.backup(backup, 21));
            CHECK(io::read_file(backup_stage).value() == residual.value());
            REQUIRE(prior.backup(backup, 22));
            prior.verify(backup);
        }
        crash(point, [&] { (void)next.save(score, 23); });
        (published(point) ? next : prior).verify(score);
        prior.verify(backup);
        if (!published(point)) {
            const auto stage = io::temp_name_for(score, 23);
            REQUIRE(fs::exists(stage));
            const auto residual = io::read_file(stage);
            REQUIRE(residual);
            REQUIRE_FALSE(next.save(score, 23));
            CHECK(io::read_file(stage).value() == residual.value());
        }
        REQUIRE(next.save(score, 24));
        next.verify(score);
        prior.verify(backup);
    }
}
#endif
