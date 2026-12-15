#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <system_error>
#include <string>
#include <thread>
#include <vector>

namespace jubelle::platform {

enum class ThreadPriority { background, normal, interactive };

struct FileResult {
    std::error_code error;
    explicit operator bool() const noexcept { return !error; }
};

// Reads the complete file. Errors are returned rather than thrown.
[[nodiscard]] FileResult read_file(const std::filesystem::path& path,
                                   std::vector<std::uint8_t>& bytes) noexcept;

// Creates or truncates a file, writes all bytes, and flushes file data to
// stable storage as far as the host operating system exposes that guarantee.
[[nodiscard]] FileResult write_file_durable(const std::filesystem::path& path,
                                            const std::vector<std::uint8_t>& bytes) noexcept;

// Replaces destination with source in the same directory. Source is flushed
// before replacement; if destination exists, backup must be a distinct path
// in that directory. On failure,
// callers must inspect destination and backup before retrying.
[[nodiscard]] FileResult atomic_replace(const std::filesystem::path& source,
                                        const std::filesystem::path& destination,
                                        const std::filesystem::path& backup) noexcept;

// Flushes directory metadata after create/rename/delete operations.
[[nodiscard]] FileResult flush_directory(const std::filesystem::path& directory) noexcept;

[[nodiscard]] std::chrono::steady_clock::time_point monotonic_now() noexcept;
[[nodiscard]] std::chrono::system_clock::time_point wall_now() noexcept;

// Starts a named worker and applies the requested best-effort OS priority.
// The callable owns its own error reporting; no exception crosses the thread.\n// join() detaches only in the self-join/error fallback to avoid std::terminate.
class Worker final {
public:
    Worker() = default;
    Worker(const Worker&) = delete;
    Worker& operator=(const Worker&) = delete;
    Worker(Worker&& other) noexcept;
    Worker& operator=(Worker&& other) noexcept;
    ~Worker();

    [[nodiscard]] std::error_code start(std::string name, ThreadPriority priority,
                                        std::function<void()> work) noexcept;
    void join() noexcept;
    [[nodiscard]] bool joinable() const noexcept;

private:
    std::thread thread_;
};

} // namespace jubelle::platform
