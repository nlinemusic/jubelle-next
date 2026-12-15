#include "jubelle/platform/platform.h"

#include <cerrno>
#include <cstdio>
#include <fstream>
#include <string>
#include <utility>

#if defined(_WIN32)
#  define NOMINMAX
#  include <windows.h>
#elif defined(__APPLE__)
#  include <fcntl.h>
#  include <pthread.h>
#  include <sched.h>
#  include <sys/stat.h>
#  include <unistd.h>
#else
#  include <pthread.h>
#  include <sched.h>
#  include <sys/stat.h>
#  include <unistd.h>
#endif

namespace jubelle::platform {
namespace {

std::error_code last_error() noexcept { return {errno, std::generic_category()}; }

#if defined(_WIN32)
std::error_code win_error() noexcept {
    return {static_cast<int>(::GetLastError()), std::system_category()};
}
#endif

void set_thread_name(const std::string& name) noexcept {
#if defined(_WIN32)
    using SetDescription = HRESULT(WINAPI*)(HANDLE, PCWSTR);
    const auto kernel = ::GetModuleHandleW(L"Kernel32.dll");
    const auto set_description = reinterpret_cast<SetDescription>(
        ::GetProcAddress(kernel, "SetThreadDescription"));
    if (set_description) {
        const int count = ::MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, nullptr, 0);
        if (count > 0) {
            std::wstring wide(static_cast<std::size_t>(count), L'\\0');
            ::MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, wide.data(), count);
            (void)set_description(::GetCurrentThread(), wide.c_str());
        }
    }
#else
    #if defined(__APPLE__)
    (void)pthread_setname_np(name.substr(0, 63).c_str());
#else
    (void)pthread_setname_np(pthread_self(), name.substr(0, 15).c_str());
#endif
#endif
}

FileResult flush_existing_file(const std::filesystem::path& path) noexcept {
#if defined(_WIN32)
    HANDLE file = ::CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return {win_error()};
    const bool ok = ::FlushFileBuffers(file) != 0;
    const auto error = ok ? std::error_code{} : win_error();
    ::CloseHandle(file);
    return {error};
#else
    const int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) return {last_error()};
#if defined(__APPLE__)
    int result = ::fcntl(fd, F_FULLFSYNC);
    if (result < 0 && (errno == EINVAL || errno == ENOTSUP)) result = ::fsync(fd);
#else
    const int result = ::fsync(fd);
#endif
    const auto error = result == 0 ? std::error_code{} : last_error();
    ::close(fd);
    return {error};
#endif
}

void set_priority(ThreadPriority priority) noexcept {
#if defined(_WIN32)
    int value = THREAD_PRIORITY_NORMAL;
    if (priority == ThreadPriority::background) value = THREAD_PRIORITY_BELOW_NORMAL;
    if (priority == ThreadPriority::interactive) value = THREAD_PRIORITY_ABOVE_NORMAL;
    (void)::SetThreadPriority(::GetCurrentThread(), value);
#else
    if (priority == ThreadPriority::normal) return;
    sched_param param{};
    int policy = SCHED_OTHER;
    if (pthread_getschedparam(pthread_self(), &policy, &param) != 0) return;
    const int low = sched_get_priority_min(policy);
    const int high = sched_get_priority_max(policy);
    if (low < 0 || high < 0) return;
    param.sched_priority = priority == ThreadPriority::interactive ? high : low;
    (void)pthread_setschedparam(pthread_self(), policy, &param);
#endif
}

} // namespace

FileResult read_file(const std::filesystem::path& path,
                     std::vector<std::uint8_t>& bytes) noexcept {
    try {
        std::ifstream input(path, std::ios::binary);
        if (!input) return {std::make_error_code(std::errc::io_error)};
        input.seekg(0, std::ios::end);
        const auto length = input.tellg();
        if (length < 0) return {std::make_error_code(std::errc::io_error)};
        std::vector<std::uint8_t> result(static_cast<std::size_t>(length));
        input.seekg(0, std::ios::beg);
        if (!result.empty()) input.read(reinterpret_cast<char*>(result.data()), length);
        if (!input && !result.empty()) return {std::make_error_code(std::errc::io_error)};
        bytes = std::move(result);
        return {};
    } catch (...) {
        return {std::make_error_code(std::errc::io_error)};
    }
}

FileResult write_file_durable(const std::filesystem::path& path,
                              const std::vector<std::uint8_t>& bytes) noexcept {
#if defined(_WIN32)
    HANDLE file = ::CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return {win_error()};
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        const DWORD chunk = static_cast<DWORD>((bytes.size() - offset) > 0x7fffffffU
            ? 0x7fffffffU : (bytes.size() - offset));
        DWORD written = 0;
        if (!::WriteFile(file, bytes.data() + offset, chunk, &written, nullptr) || written == 0) {
            const auto error = win_error(); ::CloseHandle(file); return {error};
        }
        offset += written;
    }
    // Microsoft Learn: FlushFileBuffers flushes buffered information for the file.
    const bool ok = ::FlushFileBuffers(file) != 0;
    const auto error = ok ? std::error_code{} : win_error();
    ::CloseHandle(file);
    return {error};
#else
    const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) return {last_error()};
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        const auto count = ::write(fd, bytes.data() + offset, bytes.size() - offset);
        if (count < 0) {
            if (errno == EINTR) continue;
            const auto error = last_error(); ::close(fd); return {error};
        }
        if (count == 0) { const auto error = std::make_error_code(std::errc::io_error); ::close(fd); return {error}; }
        offset += static_cast<std::size_t>(count);
    }
#if defined(__APPLE__)
    // Apple fsync(2): F_FULLFSYNC asks the drive to flush its own write cache.
    int flush_result = ::fcntl(fd, F_FULLFSYNC);
    if (flush_result < 0 && (errno == EINVAL || errno == ENOTSUP)) flush_result = ::fsync(fd);
#else
    // POSIX fsync(2): synchronize file data and metadata to the storage device.
    const int flush_result = ::fsync(fd);
#endif
    const auto error = flush_result == 0 ? std::error_code{} : last_error();
    ::close(fd);
    return {error};
#endif
}

FileResult flush_directory(const std::filesystem::path& directory) noexcept {
#if defined(_WIN32)
    HANDLE handle = ::CreateFileW(directory.c_str(), GENERIC_READ, FILE_SHARE_READ |
        FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return {win_error()};
    const bool ok = ::FlushFileBuffers(handle) != 0;
    const auto error = ok ? std::error_code{} : win_error();
    ::CloseHandle(handle);
    return {error};
#else
    const int fd = ::open(directory.c_str(), O_RDONLY
#  ifdef O_DIRECTORY
        | O_DIRECTORY
#  endif
    );
    if (fd < 0) return {last_error()};
#if defined(__APPLE__)
    int result = ::fcntl(fd, F_FULLFSYNC);
    if (result < 0 && (errno == EINVAL || errno == ENOTSUP)) result = ::fsync(fd);
#else
    const int result = ::fsync(fd);
#endif
    const auto error = result == 0 ? std::error_code{} : last_error();
    ::close(fd);
    return {error};
#endif
}

FileResult atomic_replace(const std::filesystem::path& source,
                          const std::filesystem::path& destination,
                          const std::filesystem::path& backup) noexcept {
    if (source == destination || source == backup || destination == backup ||
        source.parent_path() != destination.parent_path() ||
        source.parent_path() != backup.parent_path())
        return {std::make_error_code(std::errc::invalid_argument)};
    // The pending file must reach stable storage before its name becomes
    // the committed destination. A directory flush alone cannot make its data durable.
    const auto source_flush = flush_existing_file(source);
    if (!source_flush) return source_flush;
#if defined(_WIN32)
    const DWORD backup_attributes = ::GetFileAttributesW(backup.c_str());
    if (backup_attributes != INVALID_FILE_ATTRIBUTES) {
        if (!::DeleteFileW(backup.c_str())) return {win_error()};
    } else {
        const DWORD error = ::GetLastError();
        if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND)
            return {{static_cast<int>(error), std::system_category()}};
    }
    const DWORD destination_attributes = ::GetFileAttributesW(destination.c_str());
    if (destination_attributes != INVALID_FILE_ATTRIBUTES) {
        // Microsoft Learn: ReplaceFileW preserves destination metadata and
        // supports a same-directory backup name for recovery after failure.
        if (!::ReplaceFileW(destination.c_str(), source.c_str(), backup.c_str(),
                            0, nullptr, nullptr))
            return {win_error()};
    } else {
        const DWORD error = ::GetLastError();
        if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND)
            return {{static_cast<int>(error), std::system_category()}};
        if (!::MoveFileExW(source.c_str(), destination.c_str(),
                           MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return {win_error()};
    }
    // ReplaceFileW is not a durability barrier: flush the resulting file handle.
    HANDLE file = ::CreateFileW(destination.c_str(), GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return {win_error()};
    const bool file_ok = ::FlushFileBuffers(file) != 0;
    const auto file_error = file_ok ? std::error_code{} : win_error();
    ::CloseHandle(file);
    if (file_error) return {file_error};
#else
    std::error_code ec;
    const bool exists = std::filesystem::exists(destination, ec);
    if (ec) return {ec};
    if (exists) {
        std::filesystem::copy_file(destination, backup,
            std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) return {ec};
        std::vector<std::uint8_t> old_bytes;
        const auto read_old = read_file(destination, old_bytes);
        if (!read_old) return read_old;
        const auto backup_flush = write_file_durable(backup, old_bytes);
        if (!backup_flush) return backup_flush;
    }
    // POSIX rename within one directory atomically replaces the destination.
    std::filesystem::rename(source, destination, ec);
    if (ec) return {ec};
#endif
    const auto parent = destination.parent_path().empty() ? std::filesystem::path{"."} : destination.parent_path();
    auto folder_result = flush_directory(parent);
    if (!folder_result) return folder_result;
    return {};
}

std::chrono::steady_clock::time_point monotonic_now() noexcept {
    return std::chrono::steady_clock::now();
}
std::chrono::system_clock::time_point wall_now() noexcept {
    return std::chrono::system_clock::now();
}

std::error_code Worker::start(std::string name, ThreadPriority priority,
                              std::function<void()> work) noexcept {
    if (thread_.joinable()) return std::make_error_code(std::errc::device_or_resource_busy);
    try {
        thread_ = std::thread([name = std::move(name), priority, work = std::move(work)]() mutable {
            set_thread_name(name);
            set_priority(priority);
            try { work(); } catch (...) { /* worker boundary: exceptions do not escape */ }
        });
        return {};
    } catch (const std::system_error& error) {
        return error.code();
    } catch (...) {
        return std::make_error_code(std::errc::resource_unavailable_try_again);
    }
}
void Worker::join() noexcept {
    if (!thread_.joinable()) return;
    // Joining oneself raises std::system_error. Detach in that exceptional
    // ownership pattern so destruction cannot reach std::terminate with a
    // still-joinable std::thread. Normal callers always take the join path.
    if (thread_.get_id() == std::this_thread::get_id()) {
        try { thread_.detach(); } catch (...) {}
        return;
    }
    try {
        thread_.join();
    } catch (...) {
        // Keep the noexcept/destructor contract: a failed join must not leave
        // a joinable std::thread whose destructor would terminate the process.
        if (thread_.joinable()) {
            try { thread_.detach(); } catch (...) {}
        }
    }
}
bool Worker::joinable() const noexcept { return thread_.joinable(); }

Worker::Worker(Worker&& other) noexcept : thread_(std::move(other.thread_)) {}
Worker& Worker::operator=(Worker&& other) noexcept {
    if (this != &other) {
        join();
        thread_ = std::move(other.thread_);
    }
    return *this;
}
Worker::~Worker() { join(); }

} // namespace jubelle::platform
