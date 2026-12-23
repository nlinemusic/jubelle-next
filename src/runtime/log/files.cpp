#include <limits>
#include <jubelle/runtime/log.h>
#include <algorithm>
#include <charconv>
#include <cstdio>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <sddl.h>
#include <share.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#ifdef __APPLE__
#include <sys/mount.h>
#else
#include <sys/vfs.h>
#endif
#endif

namespace jubelle::runtime {
namespace {
namespace fs = std::filesystem;
// [confirm] SPEC-002-R-107: platform lacks private directory creation,
// local-volume checks, enumeration and exclusive buffered creation.
bool prepare(const fs::path& root, const fs::path& dir) {
    if (!root.is_absolute() || root != fs::canonical(root)) return false;
#ifdef _WIN32
    auto drive = root.root_path();
    if (drive.native().starts_with(L"\\\\") || GetDriveTypeW(drive.c_str()) != DRIVE_FIXED)
        return false;
    PSECURITY_DESCRIPTOR acl{};
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"D:P(A;OICI;FA;;;OW)", SDDL_REVISION_1, &acl, nullptr)) return false;
    SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES),acl,FALSE};
    bool ok = CreateDirectoryW(dir.c_str(),&sa) != 0;
    if (!ok && GetLastError() == ERROR_ALREADY_EXISTS) {
        auto flags = GetFileAttributesW(dir.c_str());
        ok = (flags & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
               == FILE_ATTRIBUTE_DIRECTORY &&
             SetFileSecurityW(dir.c_str(), DACL_SECURITY_INFORMATION |
                              PROTECTED_DACL_SECURITY_INFORMATION, acl);
    }
    LocalFree(acl);
    return ok;
#else
    struct statfs volume{};
    if (::statfs(root.c_str(),&volume)) return false;
#ifdef __APPLE__
    if (!(volume.f_flags & MNT_LOCAL)) return false;
#else
    // Fail closed for unknown mounts. ext, XFS, Btrfs, tmpfs, overlay.
    switch (static_cast<unsigned long>(volume.f_type)) {
        case 0xef53: case 0x58465342: case 0x9123683e:
        case 0x01021994: case 0x794c7630: break;
        default: return false;
    }
#endif
    if (::mkdir(dir.c_str(),0700) && errno != EEXIST) return false;
    struct stat st{}, parent{};
    return !::lstat(dir.c_str(),&st) && S_ISDIR(st.st_mode) &&
           !::stat(root.c_str(),&parent) && parent.st_dev == st.st_dev &&
           st.st_uid == ::geteuid() && !::chmod(dir.c_str(),0700);
#endif
}

// Only files in our numeric UTC-PID-segment namespace are candidates.
using Identity = std::array<std::int64_t,3>;
bool owned(std::string_view name, Identity& id) {
    if (!name.ends_with(".jsonl")) return false;
    name.remove_suffix(6);
    for (unsigned i=0; i<3; ++i) {
        std::int64_t n{};
        auto end = name.data()+name.size();
        auto r = std::from_chars(name.data(),end,n);
        // Retention may remove only names the decimal writer can produce.
        if (r.ec != std::errc{} || name.front()=='-' ||
            (name.front()=='0' && r.ptr-name.data()>1)) return false;
        if (i==1 && n==0) return false;
        if (i!=0 && n>std::numeric_limits<std::uint32_t>::max()) return false;
        id[i]=n;
        if (i==2) return r.ptr==end;
        if (r.ptr==end || *r.ptr!='-') return false;
        name.remove_prefix(static_cast<std::size_t>(r.ptr-name.data())+1);
    }
    return false;
}
class Local final : public LogFiles {
    fs::path root;
    std::FILE* stream{};
    std::array<char,16384> buffer{};
    unsigned segment{};
    std::int64_t start{};
public:
    explicit Local(const fs::path& path) : root(path) {}
    ~Local() override { close(); }
    bool open(std::int64_t now) noexcept override try {
        close();
        auto dir = root/"Logs";
        if (!prepare(root,dir)) return false;
        std::vector<std::pair<Identity,fs::path>> logs;
        std::uintmax_t total{};
        for (auto& item : fs::directory_iterator(dir)) {
            Identity stamp{};
            if (fs::is_regular_file(item.symlink_status()) &&
                owned(item.path().filename().string(),stamp)) {
                total += item.file_size();
                logs.emplace_back(stamp,item.path());
            }
        }
        std::sort(logs.begin(),logs.end());
        for (std::size_t i=0; i<logs.size(); ++i) {
            auto& [stamp,path]=logs[i];
            if (logs.size()-i < 10 && total <= 45000000 &&
                stamp[0] >= now-14LL*86400000) break;
            total -= fs::file_size(path);
            if (!fs::remove(path)) return false;
        }
#ifdef _WIN32
        auto pid = GetCurrentProcessId();
#else
        auto pid = ::getpid();
#endif
        if (!segment) start=now;
        do {
            auto path=dir/(std::to_string(start)+"-"+std::to_string(pid)+"-"+
                           std::to_string(segment++)+".jsonl");
#ifdef _WIN32
            stream=_wfsopen(path.c_str(),L"wbx",_SH_DENYNO);
#else
            stream=std::fopen(path.c_str(),"wbx");
#endif
        } while (!stream && errno==EEXIST);
        return stream && !std::setvbuf(stream,buffer.data(),_IOFBF,buffer.size());
    } catch (...) { return false; }
    bool append(std::string_view line) noexcept override {
        return stream && std::fwrite(line.data(),1,line.size(),stream)==line.size()
            && !std::ferror(stream);
    }
    bool flush() noexcept override {
        if (!stream || std::fflush(stream)) return false;
#ifndef _WIN32
        struct stat st{};
        return !::fstat(::fileno(stream),&st) && st.st_nlink;
#else
        return true;
#endif
    }
    void close() noexcept override {
        if (stream) std::fclose(stream);
        stream=nullptr;
    }
};
}
std::unique_ptr<LogFiles> localFiles(const fs::path& root) noexcept try {
    return std::make_unique<Local>(root);
} catch (...) { return {}; }
} // namespace jubelle::runtime
