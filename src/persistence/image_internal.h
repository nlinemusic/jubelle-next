#pragma once

#include <span>
#include <string_view>
#include <cstddef>

namespace jubelle::persistence::detail {

// R-103. The importer validates the image. At save time only check that
// the original bytes carry the signature of the claimed encoding.
inline std::string_view image_format(std::span<const std::byte> bytes) noexcept {
    if (bytes.size() < 3) return {};
    const std::string_view data(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    if (data.starts_with("\x89PNG\r\n\x1a\n")) return "png";
    if (data.starts_with("\xff\xd8\xff")) return "jpeg";
    return {};
}

} // namespace jubelle::persistence::detail
