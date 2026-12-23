// Helpers for the platform tests.
#pragma once

#include "jubelle/platform/file.h"

#include <atomic>
#include <cstddef>
#include <filesystem>
#include <string>
#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif

namespace jubelle::platform::testing {

inline Bytes bytes_of(const std::string& s) {
    Bytes b;
    for (char c : s) b.push_back(static_cast<std::byte>(c));
    return b;
}
inline std::string string_of(const Bytes& b) {
    std::string s;
    for (auto c : b) s.push_back(static_cast<char>(c));
    return s;
}

// A fresh folder, removed at the end.
class TempDir {
public:
    TempDir() {
        static std::atomic<int> n{0};
        path_ = std::filesystem::temp_directory_path() /
                ("jn-platform-test-" + std::to_string(::getpid()) + "-" + std::to_string(n++));
        std::filesystem::create_directories(path_);
    }
    ~TempDir() { std::error_code ec; std::filesystem::remove_all(path_, ec); }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
    const std::filesystem::path& path() const { return path_; }
private:
    std::filesystem::path path_;
};

inline std::string read_string(const std::filesystem::path& p) {
    auto r = read_file(p);
    return r ? string_of(r.value()) : std::string("<unreadable>");
}

} // namespace jubelle::platform::testing
