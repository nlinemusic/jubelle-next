#pragma once
#include <cstdint>
#include <string_view>

namespace jubelle::persistence::detail {
std::uint32_t zip_crc(std::string_view data) noexcept;
}
