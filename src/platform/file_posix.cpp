// jubelle_platform: file interface for Linux (CI) and macOS.
#if !defined(_WIN32)
#include "jubelle/platform/file.h"
#include "file_internal.h"

#include <cerrno>
#include <stdio.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace jubelle::platform {
namespace {

IoError map_errno(int e) {
    IoErrc c = IoErrc::io_error;
    switch (e) {
    case ENOENT: case ENOTDIR: c = IoErrc::not_found; break;
    case EEXIST: c = IoErrc::already_exists; break;
    case EACCES: case EPERM: case EROFS: c = IoErrc::permission_denied; break;
    case ENOSPC:
#ifdef EDQUOT
    case EDQUOT:
#endif
        c = IoErrc::disk_full; break;
    case EBUSY: case ETXTBSY: c = IoErrc::busy; break;
    case ENODEV: case ENXIO: case ESTALE: case ENETDOWN: case ENETUNREACH: case EHOSTUNREACH:
        c = IoErrc::volume_gone; break;
    case ENAMETOOLONG: c = IoErrc::path_too_long; break;
    case ENOTSUP: c = IoErrc::not_supported; break;
    default: break;
    }
    return IoError{c, e};
}

class Fd {
public:
    explicit Fd(int fd) : fd_(fd) {}
    Fd(const Fd&) = delete;
    Fd& operator=(const Fd&) = delete;
    ~Fd() { if (fd_ >= 0) ::close(fd_); }
    int get() const { return fd_; }
    // close() can report a delayed write error; callers that care call this.
    int close_checked() { int r = ::close(fd_); fd_ = -1; return r == 0 ? 0 : errno; }
private:
    int fd_;
};

// Flushes `fd` as strongly as the OS and volume allow.
// macOS: fsync does not ask the drive to empty its cache; F_FULLFSYNC does
//   (Apple, fsync(2): https://developer.apple.com/library/archive/documentation/System/Conceptual/ManPages_iPhoneOS/man2/fsync.2.html
//   and fcntl(2) F_FULLFSYNC). If the volume refuses F_FULLFSYNC, fall back to fsync.
// Linux: fsync(2) flushes data and metadata of the file to the device
//   (https://man7.org/linux/man-pages/man2/fsync.2.html); on a directory fd it
//   flushes the directory entries.
IoResult<FlushStrength> flush_fd(int fd) {
#if defined(__APPLE__) && defined(F_FULLFSYNC)
    if (::fcntl(fd, F_FULLFSYNC) == 0) return FlushStrength::full;
    // [confirm] SPEC-010-R-117: untested on macOS volumes; refusal codes assumed ENOTSUP/EINVAL/ENOTTY.
    if (errno != ENOTSUP && errno != EINVAL && errno != ENOTTY) return map_errno(errno);
    if (::fsync(fd) == 0) return FlushStrength::fallback;
    if (errno == EINVAL || errno == ENOTSUP) return FlushStrength::none;
    return map_errno(errno);
#else
    while (::fsync(fd) != 0) {
        if (errno == EINTR) continue;
        if (errno == EINVAL || errno == ENOTSUP || errno == EROFS) return FlushStrength::none;
        return map_errno(errno);
    }
    return FlushStrength::full;
#endif
}

IoStatus write_all(int fd, std::span<const std::byte> data) {
    std::size_t done = 0;
    while (done < data.size()) {
        ssize_t n = ::write(fd, data.data() + done, data.size() - done);
        if (n < 0) {
            if (errno == EINTR) continue;
            return map_errno(errno);
        }
        done += static_cast<std::size_t>(n);
    }
    return IoStatus::ok();
}

int open_for_write(const std::filesystem::path& p) {
    return ::open(p.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
}

} // namespace

IoResult<Bytes> read_file(const std::filesystem::path& p) {
    if (detail::on_forbidden_context()) return IoError{IoErrc::contract_violation, 0};
    if (auto n = detail::check_name_lengths(p); !n) return n.error();
    Fd fd(::open(p.c_str(), O_RDONLY | O_CLOEXEC));
    if (fd.get() < 0) return map_errno(errno);
    struct stat st{};
    if (::fstat(fd.get(), &st) != 0) return map_errno(errno);
    Bytes out;
    if (st.st_size > 0) out.reserve(static_cast<std::size_t>(st.st_size));
    std::byte buf[65536];
    for (;;) {
        ssize_t n = ::read(fd.get(), buf, sizeof buf);
        if (n < 0) {
            if (errno == EINTR) continue;
            return map_errno(errno);
        }
        if (n == 0) break;
        out.insert(out.end(), buf, buf + n);
    }
    return out;
}

IoResult<FlushStrength> write_file(const std::filesystem::path& p, std::span<const std::byte> data, bool flush) {
    if (detail::on_forbidden_context()) return IoError{IoErrc::contract_violation, 0};
    if (auto n = detail::check_name_lengths(p); !n) return n.error();
    Fd fd(open_for_write(p));
    if (fd.get() < 0) return map_errno(errno);
    if (auto s = write_all(fd.get(), data); !s) return s.error();
    FlushStrength strength = FlushStrength::none;
    if (flush) {
        auto f = flush_fd(fd.get());
        if (!f) return f.error();
        strength = f.value();
    }
    if (int e = fd.close_checked(); e != 0) return map_errno(e);
    return strength;
}

IoResult<FlushStrength> flush_directory(const std::filesystem::path& dir) {
    if (detail::on_forbidden_context()) return IoError{IoErrc::contract_violation, 0};
    if (auto n = detail::check_name_lengths(dir); !n) return n.error();
    int flags = O_RDONLY | O_CLOEXEC;
#ifdef O_DIRECTORY
    flags |= O_DIRECTORY;
#endif
    Fd fd(::open(dir.c_str(), flags));
    if (fd.get() < 0) return map_errno(errno);
    return flush_fd(fd.get());
}

IoResult<FlushStrength> flush_file(const std::filesystem::path& file) {
    if (detail::on_forbidden_context()) return IoError{IoErrc::contract_violation, 0};
    if (auto n = detail::check_name_lengths(file); !n) return n.error();
    Fd fd(::open(file.c_str(), O_RDONLY | O_CLOEXEC));
    if (fd.get() < 0) return map_errno(errno);
    return flush_fd(fd.get());
}

IoStatus remove_file(const std::filesystem::path& p) {
    if (auto n = detail::check_name_lengths(p); !n) return n.error();
    if (::unlink(p.c_str()) != 0 && errno != ENOENT) return map_errno(errno);
    return IoStatus::ok();
}

IoResult<FlushStrength> replace_file_durable(const std::filesystem::path& source,
                                             const std::filesystem::path& target,
                                             const ReplaceOptions&) {
    if (detail::on_forbidden_context()) return IoError{IoErrc::contract_violation, 0};
    if (auto n = detail::check_name_lengths(source); !n) return n.error();
    if (auto n = detail::check_name_lengths(target); !n) return n.error();
    // rename(2) replaces the target atomically within one file system: afterwards
    // the target is the old or the new file, never a mixture
    // (POSIX: https://pubs.opengroup.org/onlinepubs/9799919799/functions/rename.html;
    // Apple: SPEC-010-R-43 requires rename(T, P) on macOS).
    // [confirm] SPEC-010-R-43: macOS "SHOULD first copy to T the user-visible metadata of P
    // (permissions, Finder tags and colour labels, creation date)": mode bits staged, other metadata pending.
    if (::rename(source.c_str(), target.c_str()) != 0) return map_errno(errno);
    if (auto f = detail::fault(FaultPoint::after_replace); !f) return f.error();
    // R-117 (macOS): flush the folder's descriptor with F_FULLFSYNC, falling back to fsync.
    // The same call is the Linux equivalent (fsync on the directory).
    auto parent = target.parent_path();
    if (parent.empty()) parent = ".";
    auto d = flush_directory(parent);
    if (!d) return d.error(); // a flush failure other than "not supported" counts as failed (R-117)
    if (auto f = detail::fault(FaultPoint::after_file_flush); !f) return f.error();
    if (auto f = detail::fault(FaultPoint::after_dir_flush); !f) return f.error();
    return d.value();
}

namespace detail {
IoResult<FlushStrength> write_temp_with_faults(const std::filesystem::path& temp, std::span<const std::byte> data,
                                               bool& created, const std::filesystem::path* score) {
    if (auto n = detail::check_name_lengths(temp); !n) return n.error();
    // Backups stay private. A first score save uses the directory defaults
    // and process umask, without changing the process-wide mask.
    mode_t mode = 0600;
    bool preserve = false;
    struct stat original{};
    if (score) {
        if (::lstat(score->c_str(), &original) == 0) {
            preserve = S_ISREG(original.st_mode);
        } else if (errno == ENOENT) {
            mode = 0666;
        } else return map_errno(errno);
    }
    Fd fd(::open(temp.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, mode));
    if (fd.get() < 0) return map_errno(errno);
    created = true;
    if (auto f = fault(FaultPoint::temp_created); !f) return f.error();
    const std::size_t half = data.size() / 2;
    if (auto s = write_all(fd.get(), data.first(half)); !s) return s.error();
    if (auto f = fault(FaultPoint::temp_half_written); !f) return f.error();
    if (auto s = write_all(fd.get(), data.subspan(half)); !s) return s.error();
    if (auto f = fault(FaultPoint::temp_written); !f) return f.error();
    if (preserve && ::fchmod(fd.get(), original.st_mode & 0777u) != 0) return map_errno(errno);
    auto fl = flush_fd(fd.get());
    if (!fl) return fl.error();
    if (int e = fd.close_checked(); e != 0) return map_errno(e);
    if (auto f = fault(FaultPoint::temp_flushed); !f) return f.error();
    return fl.value();
}

// link publishes the complete staged inode or fails if the name is taken.
// Without either primitive, report failure rather than risk replacing a backup.
IoStatus publish_after_rename_error(const std::filesystem::path& temp,
                                    const std::filesystem::path& target, int error) {
    if (error != ENOSYS && error != EINVAL && error != ENOTSUP && error != EOPNOTSUPP)
        return map_errno(error);
    if (::link(temp.c_str(), target.c_str()) != 0) return map_errno(errno);
    if (::unlink(temp.c_str()) != 0) return map_errno(errno);
    return IoStatus::ok();
}

IoStatus publish_new(const std::filesystem::path& temp, const std::filesystem::path& target) {
#if defined(__APPLE__)
    if (::renamex_np(temp.c_str(), target.c_str(), RENAME_EXCL) == 0) return IoStatus::ok();
    return publish_after_rename_error(temp, target, errno);
#elif defined(__linux__) && defined(RENAME_NOREPLACE)
    if (::renameat2(AT_FDCWD, temp.c_str(), AT_FDCWD, target.c_str(), RENAME_NOREPLACE) == 0)
        return IoStatus::ok();
    return publish_after_rename_error(temp, target, errno);
#else
    return publish_after_rename_error(temp, target, ENOSYS);
#endif
}
} // namespace detail

} // namespace jubelle::platform
#endif
