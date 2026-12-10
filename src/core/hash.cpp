// jubelle_core: deterministic, seedless hashing (see jubelle/core/hash.h).
#include "jubelle/core/hash.h"

namespace jubelle::core {

HashValue hash_bytes(std::string_view bytes) noexcept {
    // The length is mixed in as a second, independent component of the key.
    return hash_combine(mix64(fnv1a64(bytes)), static_cast<HashValue>(bytes.size()));
}

HashValue hash_bytes(std::span<const std::byte> bytes) noexcept {
    HashValue state = fnv1a64_offset_basis;
    for (const std::byte b : bytes) {
        state ^= static_cast<HashValue>(b);
        state *= fnv1a64_prime;
    }
    return hash_combine(mix64(state), static_cast<HashValue>(bytes.size()));
}

} // namespace jubelle::core
