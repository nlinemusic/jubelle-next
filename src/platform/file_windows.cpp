// jubelle_platform: file interface for Windows.
// [confirm] The whole file is UNTESTED: it was written from public Microsoft
// documentation without a Windows machine (SPEC-010-R-43, R-117, C-25, T-47).
// The Windows run is manual.
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "jubelle/platform/file.h"
#include "file_internal.h"

#include <windows.h>

#include <algorithm>

namespace jubelle::platform {
namespace {

IoError map_win(DWORD e) {
    IoErrc c = IoErrc::io_error;
    switch (e) {
    case ERROR_FILE_NOT_FOUND: case ERROR_PATH_NOT_FOUND: c = IoErrc::not_found; break;
    case ERROR_ALREADY_EXISTS: case ERROR_FILE_EXISTS: c = IoErrc::already_exists; break;
    case ERROR_ACCESS_DENIED: case ERROR_WRITE_PROTECT: c = IoErrc::permission_denied; break;
    case ERROR_DISK_FULL: case ERROR_HANDLE_DISK_FULL: c = IoErrc::disk_full; break;
    case ERROR_SHARING_VIOLATION: case ERROR_LOCK_VIOLATION: c = IoErrc::busy; break;
    case ERROR_NETNAME_DELETED: case ERROR_BAD_NETPATH: case ERROR_DEV_NOT_EXIST:
    case ERROR_NOT_READY: case ERROR_UNEXP_NET_ERR: case ERROR_DEVICE_NOT_CONNECTED:
    case ERROR_NETWORK_UNREACHABLE: case ERROR_HOST_UNREACHABLE:
        c = IoErrc::volume_gone; break;
    case ERROR_FILENAME_EXCED_RANGE: c = IoErrc::path_too_long; break;
    case ERROR_INVALID_NAME: case ERROR_BAD_PATHNAME: c = IoErrc::invalid_name; break;
    case ERROR_INVALID_FUNCTION: case ERROR_NOT_SUPPORTED: c = IoErrc::not_supported; break;
    default: break;
    }
    return IoError{c, static_cast<int>(e)};
}
IoError last_error() { return map_win(::GetLastError()); }

class Handle {
public:
    explicit Handle(HANDLE h) : h_(h) {}
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    ~Handle() { if (h_ != INVALID_HANDLE_VALUE) ::CloseHandle(h_); }
    HANDLE get() const { return h_; }
    bool ok() const { return h_ != INVALID_HANDLE_VALUE; }
private:
    HANDLE h_;
};

constexpr DWORD kShareAll = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;

// FlushFileBuffers: "The file handle must have the GENERIC_WRITE access right"
// (https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers).
IoResult<FlushStrength> flush_handle(HANDLE h) {
    if (::FlushFileBuffers(h)) return FlushStrength::full;
    DWORD e = ::GetLastError();
    if (e == ERROR_INVALID_FUNCTION || e == ERROR_NOT_SUPPORTED) return FlushStrength::none;
    return map_win(e);
}

IoStatus write_all(HANDLE h, std::span<const std::byte> data) {
    std::size_t done = 0;
    while (done < data.size()) {
        const DWORD chunk = static_cast<DWORD>(std::min<std::size_t>(data.size() - done, 1u << 30));
        DWORD n = 0;
        if (!::WriteFile(h, data.data() + done, chunk, &n, nullptr)) return last_error();
        done += n;
    }
    return IoStatus::ok();
}

bool windows_path_exists(const std::filesystem::path& p) {
    return ::GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}

// MoveFileExW with MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH
// (https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw).
// Not relied on for durability (SPEC-010-R-117); write-through is requested as an extra.
bool move_replace(const std::filesystem::path& from, const std::filesystem::path& to) {
    return ::MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

} // namespace

IoResult<Bytes> read_file(const std::filesystem::path& p) {
    if (detail::on_forbidden_context()) return IoError{IoErrc::contract_violation, 0};
    if (auto n = detail::check_name_lengths(p); !n) return n.error();
    Handle h(::CreateFileW(p.c_str(), GENERIC_READ, kShareAll, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (!h.ok()) return last_error();
    Bytes out;
    LARGE_INTEGER size{};
    if (::GetFileSizeEx(h.get(), &size) && size.QuadPart > 0) out.reserve(static_cast<std::size_t>(size.QuadPart));
    std::byte buf[65536];
    for (;;) {
        DWORD n = 0;
        if (!::ReadFile(h.get(), buf, sizeof buf, &n, nullptr)) return last_error();
        if (n == 0) break;
        out.insert(out.end(), buf, buf + n);
    }
    return out;
}

IoResult<FlushStrength> write_file(const std::filesystem::path& p, std::span<const std::byte> data, bool flush) {
    if (detail::on_forbidden_context()) return IoError{IoErrc::contract_violation, 0};
    if (auto n = detail::check_name_lengths(p); !n) return n.error();
    Handle h(::CreateFileW(p.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!h.ok()) return last_error();
    if (auto s = write_all(h.get(), data); !s) return s.error();
    FlushStrength st = FlushStrength::none;
    if (flush) {
        auto f = flush_handle(h.get());
        if (!f) return f.error();
        st = f.value();
    }
    return st;
}

IoResult<FlushStrength> flush_file(const std::filesystem::path& file) {
    if (detail::on_forbidden_context()) return IoError{IoErrc::contract_violation, 0};
    if (auto n = detail::check_name_lengths(file); !n) return n.error();
    Handle h(::CreateFileW(file.c_str(), GENERIC_WRITE, kShareAll, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!h.ok()) return last_error();
    return flush_handle(h.get());
}

IoResult<FlushStrength> flush_directory(const std::filesystem::path& dir) {
    if (detail::on_forbidden_context()) return IoError{IoErrc::contract_violation, 0};
    if (auto n = detail::check_name_lengths(dir); !n) return n.error();
    // Candidate method of SPEC-010-R-117: a handle to the folder opened with backup semantics
    // (CreateFileW, FILE_FLAG_BACKUP_SEMANTICS:
    // https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew), then FlushFileBuffers.
    // [confirm] SPEC-010-R-117, C-25, T-47: Microsoft's FlushFileBuffers page says nothing about
    // directory handles; whether this makes the folder entry durable is not established.
    // Access denied while opening the folder for writing is treated as "not supported"
    // (strength none) because nothing stronger is available.
    Handle h(::CreateFileW(dir.c_str(), GENERIC_WRITE, kShareAll, nullptr, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS, nullptr));
    if (!h.ok()) {
        DWORD e = ::GetLastError();
        if (e == ERROR_ACCESS_DENIED) return FlushStrength::none;
        return map_win(e);
    }
    auto f = flush_handle(h.get());
    if (!f && f.error().os_error == static_cast<int>(ERROR_ACCESS_DENIED)) return FlushStrength::none;
    return f;
}

IoStatus remove_file(const std::filesystem::path& p) {
    if (auto n = detail::check_name_lengths(p); !n) return n.error();
    if (!::DeleteFileW(p.c_str())) {
        DWORD e = ::GetLastError();
        if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) return map_win(e);
    }
    return IoStatus::ok();
}

IoResult<FlushStrength> replace_file_durable(const std::filesystem::path& source,
                                             const std::filesystem::path& target,
                                             const ReplaceOptions& options) {
    if (detail::on_forbidden_context()) return IoError{IoErrc::contract_violation, 0};
    if (auto n = detail::check_name_lengths(source); !n) return n.error();
    if (auto n = detail::check_name_lengths(target); !n) return n.error();
    if (auto n = detail::check_name_lengths(options.backup); !n) return n.error();
    bool replaced = false;
    bool made_backup = false;
    if (windows_path_exists(target)) {
        // ReplaceFileW with a backup name, same folder
        // (https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-replacefilew).
        // [confirm] SPEC-010-R-43, C-25: the page could not be read in the session that wrote this
        // code; the failure codes below are recalled: ERROR_UNABLE_TO_REMOVE_REPLACED (1175: nothing
        // changed), ERROR_UNABLE_TO_MOVE_REPLACEMENT (1176: both files keep their names),
        // ERROR_UNABLE_TO_MOVE_REPLACEMENT_2 (1177: the old content is under the backup name, the
        // source keeps its name).
        const wchar_t* backup = options.backup.empty() ? nullptr : options.backup.c_str();
        // Never reuse a recovery name left by an earlier interrupted save.
        if (backup) {
            if (::GetFileAttributesW(backup) != INVALID_FILE_ATTRIBUTES) return map_win(ERROR_ALREADY_EXISTS);
            const DWORD status = ::GetLastError();
            if (status != ERROR_FILE_NOT_FOUND) return map_win(status);
        }
        if (::ReplaceFileW(target.c_str(), source.c_str(), backup, 0, nullptr, nullptr)) {
            replaced = true;
            made_backup = backup != nullptr;
        } else {
            const DWORD err = ::GetLastError();
            // Whatever happened, afterwards P must hold the old or the new content.
            if (!windows_path_exists(target)) {
                if (windows_path_exists(source)) {
                    // 1177 shape: finish the move of the new content to P ...
                    if (move_replace(source, target)) replaced = true;
                }
                if (!replaced && backup && windows_path_exists(options.backup)) {
                    // ... or put the old content back under P.
                    (void)move_replace(options.backup, target);
                }
            }
            if (!replaced) return map_win(err);
        }
    } else {
        // P does not exist: the documented fallback.
        if (!move_replace(source, target)) return last_error();
        replaced = true;
    }
    if (auto f = detail::fault(FaultPoint::after_replace); !f) return f.error();
    // R-117: neither call is relied on for durability. Flush the replaced file P, then the folder.
    auto ff = flush_file(target);
    if (!ff) return ff.error();
    if (auto f = detail::fault(FaultPoint::after_file_flush); !f) return f.error();
    auto parent = target.parent_path();
    if (parent.empty()) parent = L".";
    auto fd = flush_directory(parent);
    if (!fd) return fd.error();
    if (options.delete_backup && made_backup) (void)remove_file(options.backup);
    if (auto f = detail::fault(FaultPoint::after_dir_flush); !f) return f.error();
    return fd.value();
}

namespace detail {
IoResult<FlushStrength> write_temp_with_faults(const std::filesystem::path& temp, std::span<const std::byte> data,
                                               bool& created, const std::filesystem::path*) {
    if (auto n = detail::check_name_lengths(temp); !n) return n.error();
    Handle h(::CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!h.ok()) return last_error();
    created = true;
    if (auto f = fault(FaultPoint::temp_created); !f) return f.error();
    const std::size_t half = data.size() / 2;
    if (auto s = write_all(h.get(), data.first(half)); !s) return s.error();
    if (auto f = fault(FaultPoint::temp_half_written); !f) return f.error();
    if (auto s = write_all(h.get(), data.subspan(half)); !s) return s.error();
    if (auto f = fault(FaultPoint::temp_written); !f) return f.error();
    auto fl = flush_handle(h.get());
    if (!fl) return fl.error();
    if (auto f = fault(FaultPoint::temp_flushed); !f) return f.error();
    return fl.value();
}

// An existence probe followed by ordinary rename would race another save.
IoStatus publish_new(const std::filesystem::path& temp, const std::filesystem::path& target) {
    if (!::MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH)) return last_error();
    return IoStatus::ok();
}
} // namespace detail

} // namespace jubelle::platform
#endif
