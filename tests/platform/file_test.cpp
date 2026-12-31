#include "test_support.h"
#include "jubelle/platform/thread.h"

#include <catch2/catch_test_macros.hpp>

using namespace jubelle::platform;
using namespace jubelle::platform::testing;

TEST_CASE("SPEC-010-R-43 backup and temporary names follow .~<8 hex>.<ext>.old", "[platform][file]") {
    CHECK(backup_name_for("/d/Song.jnx", 0xA1B2C3D4u) == std::filesystem::path("/d/.~a1b2c3d4.jnx.old"));
    CHECK(backup_name_for("/d/Song", 0x1u) == std::filesystem::path("/d/.~00000001.old"));
    CHECK(temp_name_for("/d/Song.jnx", 0xFFu) == std::filesystem::path("/d/.~000000ff.jnx.tmp"));
}

TEST_CASE("SPEC-010-R-43 replace puts the new content at the target and removes the source", "[platform][file]") {
    TempDir d;
    const auto p = d.path() / "Song.jnx";
    const auto t = d.path() / "tmp.jnx";
    REQUIRE(write_file(p, bytes_of("old"), true));
    REQUIRE(write_file(t, bytes_of("new"), true));
    ReplaceOptions o;
    o.backup = backup_name_for(p, 7);
    o.delete_backup = true;
    auto r = replace_file_durable(t, p, o);
    REQUIRE(r);
    CHECK(read_string(p) == "new");
    CHECK_FALSE(std::filesystem::exists(t));
    CHECK_FALSE(std::filesystem::exists(o.backup));
}

TEST_CASE("SPEC-010-R-43 replace works when the target does not exist yet", "[platform][file]") {
    TempDir d;
    const auto p = d.path() / "New.jnx";
    const auto t = d.path() / "tmp.jnx";
    REQUIRE(write_file(t, bytes_of("first"), true));
    REQUIRE(replace_file_durable(t, p, {}));
    CHECK(read_string(p) == "first");
}

TEST_CASE("SPEC-010-R-43 a failed replace leaves the old content and maps the error", "[platform][file]") {
    TempDir d;
    const auto p = d.path() / "Song.jnx";
    REQUIRE(write_file(p, bytes_of("old"), true));
    auto r = replace_file_durable(d.path() / "missing.jnx", p, {});
    REQUIRE_FALSE(r);
    CHECK(r.error().code == IoErrc::not_found);
    CHECK(read_string(p) == "old");
}

TEST_CASE("SPEC-010-R-45 errors are mapped to the categories of the failure table", "[platform][file]") {
    TempDir d;
    CHECK(read_file(d.path() / "nope").error().code == IoErrc::not_found);
    CHECK(write_file(d.path() / "no-folder" / "x", bytes_of("x"), false).error().code == IoErrc::not_found);
    CHECK(write_file(d.path() / std::string(300, 'a'), bytes_of("x"), false).error().code == IoErrc::path_too_long);
#ifndef _WIN32
    // POSIX folder permissions; a read-only attribute on a Windows folder
    // does not stop files being created in it.
    if (::geteuid() != 0) {
        const auto ro = d.path() / "ro";
        std::filesystem::create_directory(ro);
        std::filesystem::permissions(ro, std::filesystem::perms::owner_read | std::filesystem::perms::owner_exec);
        CHECK(write_file(ro / "x", bytes_of("x"), false).error().code == IoErrc::permission_denied);
        std::filesystem::permissions(ro, std::filesystem::perms::owner_all);
    }
#endif
}

TEST_CASE("SPEC-010-R-117 file and folder flushes succeed and report their strength", "[platform][file]") {
    TempDir d;
    const auto p = d.path() / "a.bin";
    auto w = write_file(p, bytes_of("data"), true);
    REQUIRE(w);
    CHECK(w.value() != FlushStrength::none);
    auto ff = flush_file(p);
    REQUIRE(ff);
    auto fd = flush_directory(d.path());
    REQUIRE(fd);
    CHECK(fd.value() != FlushStrength::none);
    CHECK(flush_directory(d.path() / "gone").error().code == IoErrc::not_found);
    CHECK(flush_file(d.path() / "gone").error().code == IoErrc::not_found);
}

TEST_CASE("SPEC-010-R-117 replace is reported successful only after the flushes", "[platform][file]") {
    // The hook records the order of the write path's points.
    static std::vector<FaultPoint> seen;
    seen.clear();
    set_fault_hook([](FaultPoint p) { seen.push_back(p); return IoStatus::ok(); });
    TempDir d;
    const auto p = d.path() / "S.jnx";
    auto r = save_file_atomically(p, bytes_of("content"), 1);
    set_fault_hook(nullptr);
    REQUIRE(r);
    const std::vector<FaultPoint> expected{FaultPoint::temp_created, FaultPoint::temp_half_written,
        FaultPoint::temp_written, FaultPoint::temp_flushed, FaultPoint::before_replace,
        FaultPoint::after_replace, FaultPoint::after_file_flush, FaultPoint::after_dir_flush};
    CHECK(seen == expected);
}

TEST_CASE("SPEC-010-R-117 a failing flush step fails the save and keeps the old or new file", "[platform][file]") {
    TempDir d;
    const auto p = d.path() / "S.jnx";
    REQUIRE(write_file(p, bytes_of("old"), true));
    set_fault_hook([](FaultPoint f) -> IoStatus {
        return f == FaultPoint::temp_flushed ? IoStatus(IoError{IoErrc::disk_full, 28}) : IoStatus::ok();
    });
    auto r = save_file_atomically(p, bytes_of("new"), 2);
    set_fault_hook(nullptr);
    REQUIRE_FALSE(r);
    CHECK(r.error().code == IoErrc::disk_full);
    CHECK(read_string(p) == "old");
    CHECK_FALSE(std::filesystem::exists(temp_name_for(p, 2))); // surplus temp removed

    set_fault_hook([](FaultPoint f) -> IoStatus {
        return f == FaultPoint::after_replace ? IoStatus(IoError{IoErrc::io_error, 5}) : IoStatus::ok();
    });
    r = save_file_atomically(p, bytes_of("newer"), 3);
    set_fault_hook(nullptr);
    REQUIRE_FALSE(r);                       // not reported as durable ...
    CHECK(read_string(p) == "newer");       // ... but the file holds the new content, whole
}

TEST_CASE("SPEC-010-R-41 save_file_atomically round-trips content of several sizes", "[platform][file]") {
    TempDir d;
    const auto p = d.path() / "S.jnx";
    for (std::size_t n : {std::size_t{0}, std::size_t{1}, std::size_t{4097}, std::size_t{300000}}) {
        std::string s(n, 'x');
        for (std::size_t i = 0; i < n; ++i) s[i] = static_cast<char>('a' + i % 26);
        REQUIRE(save_file_atomically(p, bytes_of(s), static_cast<std::uint32_t>(n)));
        CHECK(read_string(p) == s);
    }
}

TEST_CASE("SPEC-002-R-06 file calls on E are contract violations in checked builds", "[platform][file]") {
    TempDir d;
    const auto p = d.path() / "a.bin";
    REQUIRE(write_file(p, bytes_of("x"), false));
    set_current_context(Context::E);
    const auto before = contract_violation_count();
    auto r = read_file(p);
    set_current_context(Context::none);
#if JUBELLE_CHECK_LEVEL >= 2
    REQUIRE_FALSE(r);
    CHECK(r.error().code == IoErrc::contract_violation);
    CHECK(contract_violation_count() == before + 1);
#else
    CHECK(r);
    CHECK(contract_violation_count() == before);
#endif
}

TEST_CASE("SPEC-020-R-133 the journal folder can be flushed after creating and renaming files", "[platform][file]") {
    TempDir d;
    const auto seg = d.path() / "seg-1.tmp";
    REQUIRE(write_file(seg, bytes_of("segment"), true));
    std::filesystem::rename(seg, d.path() / "seg-1");
    auto f = flush_directory(d.path());
    REQUIRE(f);
    CHECK(f.value() != FlushStrength::none);
}

TEST_CASE("SPEC-010-R-41 a save collision preserves the existing temporary file", "[platform][file]") {
    TempDir d;
    const auto score = d.path() / "Score.jnx";
    const auto temp = temp_name_for(score, 42);
    REQUIRE(write_file(score, bytes_of("old"), true));
    REQUIRE(write_file(temp, bytes_of("previous recovery data"), true));
    const auto result = save_file_atomically(score, bytes_of("new"), 42);
    CHECK_FALSE(result);
    if (!result) CHECK(result.error().code == IoErrc::already_exists);
    CHECK(read_string(score) == "old");
    CHECK(read_string(temp) == "previous recovery data");
    REQUIRE(save_file_atomically(score, bytes_of("new"), 43));
    CHECK(read_string(score) == "new");
    CHECK(read_string(temp) == "previous recovery data");
}

TEST_CASE("SPEC-010-R-42 altered staged bytes never replace the score", "[platform][file]") {
    TempDir d;
    const auto score = d.path() / "Score.jnx";
    static std::filesystem::path temp;
    temp = temp_name_for(score, 27);
    static std::string changed;
    for (const auto* replacement : {"neX", "ne", "new!"}) {
        changed = replacement;
        CAPTURE(changed);
        REQUIRE(write_file(score, bytes_of("old"), true));
        set_fault_hook([](FaultPoint point) -> IoStatus {
            if (point == FaultPoint::temp_flushed) {
                auto write = write_file(temp, bytes_of(changed), true);
                if (!write) return write.error();
            }
            return IoStatus::ok();
        });
        const auto result = save_file_atomically(score, bytes_of("new"), 27);
        set_fault_hook(nullptr);
        CHECK_FALSE(result);
        if (!result) CHECK(result.error().code == IoErrc::io_error);
        CHECK(read_string(score) == "old");
        CHECK_FALSE(std::filesystem::exists(temp));
    }
}

#ifndef _WIN32
TEST_CASE("SPEC-010-R-42 a staged link to matching bytes cannot become the score", "[platform][file]") {
    TempDir d;
    const auto score = d.path() / "Score.jnx";
    static std::filesystem::path temp, other;
    temp = temp_name_for(score, 31);
    other = d.path() / "Other.jnx";
    REQUIRE(write_file(other, bytes_of("new"), true));
    REQUIRE(write_file(score, bytes_of("old"), true));
    static bool symbolic;
    static bool swapped;
    for (const bool use_symlink : {true, false}) {
        CAPTURE(use_symlink);
        symbolic = use_symlink;
        swapped = false;
        set_fault_hook([](FaultPoint point) -> IoStatus {
            if (point == FaultPoint::before_replace) {
                std::error_code ec;
                if (!std::filesystem::remove(temp, ec)) return IoError{IoErrc::io_error, 0};
                if (symbolic) std::filesystem::create_symlink(other, temp, ec);
                else std::filesystem::create_hard_link(other, temp, ec);
                swapped = !ec;
            }
            return IoStatus::ok();
        });
        const auto result = save_file_atomically(score, bytes_of("new"), 31);
        set_fault_hook(nullptr);
        REQUIRE(swapped);
        CHECK_FALSE(result);
        CHECK_FALSE(std::filesystem::equivalent(score, other));
        CHECK(read_string(score) == "old");
        CHECK(read_string(other) == "new");
        CHECK_FALSE(std::filesystem::exists(temp));
    }
    REQUIRE(save_file_atomically(score, bytes_of("retry"), 31));
    CHECK(read_string(other) == "new");
}
#endif

TEST_CASE("SPEC-010-R-41 embedded nulls cannot redirect a save to a shorter path", "[platform][file]") {
    TempDir d;
    const auto score = d.path() / "Original.jnx";
    REQUIRE(write_file(score, bytes_of("old"), true));
    auto name = score.native();
    name.push_back(std::filesystem::path::value_type{});
    name += std::filesystem::path("Other.jnx").native();
    const std::filesystem::path invalid(name);
    static bool staged;
    staged = false;
    set_fault_hook([](FaultPoint point) -> IoStatus {
        if (point == FaultPoint::temp_created) staged = true;
        return IoStatus::ok();
    });
    const auto saved = save_file_atomically(invalid, bytes_of("new"), 55);
    set_fault_hook(nullptr);
    CHECK_FALSE(staged);
    REQUIRE_FALSE(saved);
    CHECK(saved.error().code == IoErrc::invalid_name);
    CHECK_FALSE(std::filesystem::exists(temp_name_for(score, 55)));
    CHECK_FALSE(read_file(invalid));
    CHECK_FALSE(write_file(invalid, bytes_of("wrong"), true));
    CHECK_FALSE(remove_file(invalid));
    CHECK(read_string(score) == "old");
    REQUIRE(save_file_atomically(score, bytes_of("retry"), 55));
    CHECK(read_string(score) == "retry");
}

TEST_CASE("SPEC-010-R-41 a first save cannot stage at the destination itself", "[platform][file]") {
    TempDir d;
    const auto target = temp_name_for(d.path() / "Draft.tmp", 19);
    REQUIRE(temp_name_for(target, 19) == target);
    const auto variant = d.path() / ".~00000013.TMP.TMP";
    CHECK_FALSE(save_file_atomically(variant, bytes_of("draft"), 19));
    CHECK_FALSE(std::filesystem::exists(variant));
    const auto result = save_file_atomically(target, bytes_of("draft"), 19);
    REQUIRE_FALSE(result);
    CHECK(result.error().code == IoErrc::already_exists);
    CHECK_FALSE(std::filesystem::exists(target));
    REQUIRE(save_file_atomically(target, bytes_of("draft"), 20));
    CHECK(read_string(target) == "draft");
}

TEST_CASE("SPEC-010-R-43 existing recovery data survives first save and replacement", "[platform][file]") {
    TempDir d;
    const auto target = d.path() / "Song.jnx";
    const auto recovery = backup_name_for(target, 19);
    REQUIRE(write_file(recovery, bytes_of("recover me"), true));
    REQUIRE(save_file_atomically(target, bytes_of("first"), 19));
    REQUIRE(read_string(recovery) == "recover me");
    const auto result = save_file_atomically(target, bytes_of("second"), 19);
#ifdef _WIN32
    REQUIRE_FALSE(result);
    CHECK(result.error().code == IoErrc::already_exists);
    CHECK(read_string(target) == "first");
    CHECK_FALSE(std::filesystem::exists(temp_name_for(target, 19)));
    REQUIRE(save_file_atomically(target, bytes_of("second"), 20));
#else
    REQUIRE(result);
#endif
    CHECK(read_string(target) == "second");
    CHECK(read_string(recovery) == "recover me");
}

#ifndef _WIN32
#include "../../src/platform/file_internal.h"
#include <cerrno>
#include <fcntl.h>

TEST_CASE("SPEC-010-R-43 save retains shared mode and respects new-file defaults", "[platform][file]") {
    TempDir dir;
    const auto score = dir.path() / "Shared.jnx";
    const auto sample = dir.path() / "default";
    const int fd = ::open(sample.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0666);
    REQUIRE(fd >= 0);
    REQUIRE(::close(fd) == 0);
    REQUIRE(save_file_atomically(score, bytes_of("initial"), 1));
    CHECK(std::filesystem::status(score).permissions() == std::filesystem::status(sample).permissions());
    using P = std::filesystem::perms;
    for (const auto mode : {P::owner_read | P::owner_write | P::group_read | P::group_write,
                            P::owner_read | P::owner_write}) {
        std::filesystem::permissions(score, mode);
        REQUIRE(save_file_atomically(score, bytes_of("replacement"), 2));
        CHECK(std::filesystem::status(score).permissions() == mode);
    }
}

TEST_CASE("SPEC-010-R-64 unsupported exclusive rename never replaces a backup", "[platform][file]") {
    TempDir dir;
    const auto stage = dir.path() / "stage";
    const auto target = dir.path() / "backup";
    using jubelle::platform::detail::publish_after_rename_error;
    REQUIRE(write_file(stage, bytes_of("first"), true));
    REQUIRE_FALSE(publish_after_rename_error(stage, target, EACCES));
    REQUIRE_FALSE(std::filesystem::exists(target));
    REQUIRE(publish_after_rename_error(stage, target, ENOTSUP));
    REQUIRE_FALSE(std::filesystem::exists(stage));
    REQUIRE(write_file(stage, bytes_of("second"), true));
    const auto collision = publish_after_rename_error(stage, target, ENOSYS);
    REQUIRE_FALSE(collision);
    CHECK(collision.error().code == IoErrc::already_exists);
    CHECK(read_string(target) == "first");
    CHECK(read_string(stage) == "second");
}
#endif
