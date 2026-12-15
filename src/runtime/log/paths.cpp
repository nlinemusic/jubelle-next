#include <jubelle/runtime/log.h>

namespace jubelle::runtime {
namespace {
// [confirm] SPEC-002-R-104: native extension provisional per SPEC-010.
constexpr const char* extensions[]{"", ".jubelle", ".musicxml", ".mxl", ".mid", ".midi"};
}
PathToken Paths::token(Root root, const std::filesystem::path& path) {
    unsigned ext = 0;
    for (unsigned i = 1; i < std::size(extensions); ++i)
        if (path.extension() == extensions[i]) ext = i;
    return files_.try_emplace(path, PathToken(root, files_.size()+1, ext)).first->second;
}
std::string_view PathToken::extension() const noexcept { return extensions[extension_]; }
} // namespace jubelle::runtime
