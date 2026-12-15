// Crash simulation (T-M01-05b acceptance): the process is killed between the
// steps of the write path, then the target is checked. Linux only; on Windows
// and macOS the same test is a manual run [confirm].
// What this shows: that at every step the target holds the old or the new
// content, whole. It does NOT show power-loss durability: killing a process
// leaves the page cache intact. That is SPEC-010 test T-47 on real hardware.
#include "test_support.h"

#include <catch2/catch_test_macros.hpp>

#include <csignal>
#include <sys/wait.h>

using namespace jubelle::platform;
using namespace jubelle::platform::testing;

namespace {
FaultPoint g_kill_at;
IoStatus kill_hook(FaultPoint p) {
    if (p == g_kill_at) ::raise(SIGKILL); // no destructors, no flush: a crash
    return IoStatus::ok();
}

// Runs the save in a child that dies at `at`. Returns true if the child was killed.
bool run_child(const std::filesystem::path& target, const std::string& content, FaultPoint at) {
    pid_t pid = ::fork();
    REQUIRE(pid >= 0);
    if (pid == 0) {
        g_kill_at = at;
        set_fault_hook(&kill_hook);
        (void)save_file_atomically(target, bytes_of(content), 0xC0FFEE);
        ::_exit(0); // reached only if the point was never hit
    }
    int status = 0;
    REQUIRE(::waitpid(pid, &status, 0) == pid);
    return WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL;
}

constexpr FaultPoint kAll[] = {FaultPoint::temp_created, FaultPoint::temp_half_written, FaultPoint::temp_written,
    FaultPoint::temp_flushed, FaultPoint::before_replace, FaultPoint::after_replace,
    FaultPoint::after_file_flush, FaultPoint::after_dir_flush};

bool is_before_replace(FaultPoint p) {
    return p == FaultPoint::temp_created || p == FaultPoint::temp_half_written || p == FaultPoint::temp_written ||
           p == FaultPoint::temp_flushed || p == FaultPoint::before_replace;
}
} // namespace

TEST_CASE("SPEC-010-R-43 crash between write steps leaves the old or the new file intact", "[platform][crash]") {
    const std::string old_content(70000, 'o');
    const std::string new_content(90000, 'n');
    for (FaultPoint at : kAll) {
        DYNAMIC_SECTION("killed at point " << static_cast<int>(at)) {
            TempDir d;
            const auto p = d.path() / "Song.jnx";
            REQUIRE(write_file(p, bytes_of(old_content), true));
            REQUIRE(run_child(p, new_content, at));
            const std::string now = read_string(p);
            CHECK((now == old_content || now == new_content)); // never partial, never missing
            // The point of no return is the rename.
            CHECK(now == (is_before_replace(at) ? old_content : new_content));
        }
    }
}

TEST_CASE("SPEC-010-R-43 crash during the first save leaves no partial target", "[platform][crash]") {
    const std::string new_content(50000, 'n');
    for (FaultPoint at : kAll) {
        DYNAMIC_SECTION("killed at point " << static_cast<int>(at)) {
            TempDir d;
            const auto p = d.path() / "Song.jnx";
            REQUIRE(run_child(p, new_content, at));
            if (is_before_replace(at)) {
                CHECK_FALSE(std::filesystem::exists(p));
            } else {
                CHECK(read_string(p) == new_content);
            }
        }
    }
}

TEST_CASE("SPEC-010-R-53 a crash leaves only a .tmp beside the target, which names the leftover to clean", "[platform][crash]") {
    TempDir d;
    const auto p = d.path() / "Song.jnx";
    REQUIRE(write_file(p, bytes_of("old"), true));
    REQUIRE(run_child(p, "new-content", FaultPoint::temp_flushed));
    CHECK(read_string(p) == "old");
    // The leftover has the documented hidden name, so the start-up rule (not part of this
    // task) can find it. [confirm] SPEC-010-R-53 recovery is implemented by a later task.
    CHECK(std::filesystem::exists(temp_name_for(p, 0xC0FFEE)));
    CHECK(remove_file(temp_name_for(p, 0xC0FFEE)));
}
