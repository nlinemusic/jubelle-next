// CF-002 boilerplate, R-76 (c): arithmetic and encodings
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace name {

// A01 clamp written out
inline int a01(int value, int lo, int hi)
{
    if (value < lo) {
        return lo;
    }
    if (value > hi) {
        return hi;
    }
    return value;
}

// A02 clamp with the conditional operator
inline double a02(double value, double lo, double hi)
{
    return value < lo ? lo : (value > hi ? hi : value);
}

// A03 absolute value and sign
inline int a03(int value)
{
    int abs = value < 0 ? -value : value;
    int sign = (value > 0) - (value < 0);
    return abs * sign;
}

// A04 greatest common divisor, Euclid
inline int a04(int a, int b)
{
    while (b != 0) {
        int t = a % b;
        a = b;
        b = t;
    }
    return a;
}

// A05 recursive gcd
inline long long a05(long long a, long long b)
{
    return b == 0 ? a : a05(b, a % b);
}

// A06 least common multiple via gcd
inline long long a06(long long a, long long b)
{
    if (a == 0 || b == 0) {
        return 0;
    }
    return a / a05(a, b) * b;
}

// A07 power of two test
inline bool a07(std::uint32_t x)
{
    return x != 0 && (x & (x - 1)) == 0;
}

// A08 next power of two by bit smearing
inline std::uint32_t a08(std::uint32_t v)
{
    v--;
    v |= v >> 1;
    v |= v >> 2;
    v |= v >> 4;
    v |= v >> 8;
    v |= v >> 16;
    v++;
    return v;
}

// A09 round up to a multiple, align up
inline std::size_t a09(std::size_t value, std::size_t align)
{
    std::size_t a = (value + align - 1) / align * align;
    std::size_t b = (value + align - 1) & ~(align - 1);
    return a < b ? a : b;
}

// A10 integer division rounding up
inline int a10(int num, int den)
{
    return (num + den - 1) / den;
}

// A11 positive modulo
inline int a11(int a, int b)
{
    return ((a % b) + b) % b;
}

// A12 set, clear, toggle and test bits
inline std::uint32_t a12(std::uint32_t flags, unsigned bit)
{
    flags |= (1u << bit);
    flags &= ~(1u << bit);
    flags ^= (1u << bit);
    bool set = (flags >> bit) & 1u;
    bool test = (flags & (1u << bit)) != 0;
    return flags + set + test;
}

// A13 counting set bits by clearing lowest
inline int a13(std::uint32_t x)
{
    int count = 0;
    while (x) {
        x &= x - 1;
        ++count;
    }
    return count;
}

// A14 byte swap of 16 and 32 bits
inline std::uint16_t a14(std::uint16_t v)
{
    return static_cast<std::uint16_t>((v >> 8) | (v << 8));
}

inline std::uint32_t b14(std::uint32_t v)
{
    return ((v & 0xFF000000u) >> 24) | ((v & 0x00FF0000u) >> 8) | ((v & 0x0000FF00u) << 8) | ((v & 0x000000FFu) << 24);
}

// A15 read little-endian integers from bytes
inline std::uint32_t a15(const std::uint8_t* p)
{
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8)
           | (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

inline std::uint16_t b15(const std::uint8_t* p)
{
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}

// A16 read big-endian integers from bytes
inline std::uint32_t a16(const std::uint8_t* p)
{
    return (static_cast<std::uint32_t>(p[0]) << 24) | (static_cast<std::uint32_t>(p[1]) << 16)
           | (static_cast<std::uint32_t>(p[2]) << 8) | static_cast<std::uint32_t>(p[3]);
}

inline std::uint16_t b16(const std::uint8_t* p)
{
    return static_cast<std::uint16_t>((p[0] << 8) | p[1]);
}

// A17 write little-endian integers to bytes
inline void a17(std::uint8_t* p, std::uint32_t v)
{
    p[0] = static_cast<std::uint8_t>(v & 0xFF);
    p[1] = static_cast<std::uint8_t>((v >> 8) & 0xFF);
    p[2] = static_cast<std::uint8_t>((v >> 16) & 0xFF);
    p[3] = static_cast<std::uint8_t>((v >> 24) & 0xFF);
}

// A18 write big-endian integers to bytes
inline void a18(std::vector<std::uint8_t>& out, std::uint32_t v)
{
    out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
}

// A19 hex digit to value
inline int a19(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

// A20 bytes to lowercase hex string
inline std::string a20(const std::uint8_t* data, std::size_t size)
{
    static const char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(size * 2);
    for (std::size_t i = 0; i < size; ++i) {
        out.push_back(digits[data[i] >> 4]);
        out.push_back(digits[data[i] & 0x0F]);
    }
    return out;
}

// A21 UTF-8 encoding of one code point
inline void a21(std::string& out, std::uint32_t cp)
{
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

// A22 UTF-8 sequence length from lead byte
inline int a22(unsigned char c)
{
    if (c < 0x80) {
        return 1;
    }
    if ((c & 0xE0) == 0xC0) {
        return 2;
    }
    if ((c & 0xF0) == 0xE0) {
        return 3;
    }
    if ((c & 0xF8) == 0xF0) {
        return 4;
    }
    return 0;
}

// A23 FNV-1a 64-bit hash, published constants
inline std::uint64_t a23(const std::uint8_t* data, std::size_t size)
{
    std::uint64_t h = 14695981039346656037ull;
    for (std::size_t i = 0; i < size; ++i) {
        h ^= data[i];
        h *= 1099511628211ull;
    }
    return h;
}

// A24 FNV-1a 32-bit hash over a string
inline std::uint32_t a24(const std::string& s)
{
    std::uint32_t h = 2166136261u;
    for (unsigned char c : s) {
        h ^= c;
        h *= 16777619u;
    }
    return h;
}

// A25 CRC-32 table-driven, reflected polynomial
inline std::uint32_t a25(const std::uint8_t* data, std::size_t size)
{
    static std::array<std::uint32_t, 256> table = [] {
        std::array<std::uint32_t, 256> t{};
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            }
            t[i] = c;
        }
        return t;
    }();
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < size; ++i) {
        crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

// A26 CRC-32 bitwise without a table
inline std::uint32_t a26(const std::uint8_t* data, std::size_t size)
{
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int k = 0; k < 8; ++k) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

// A27 Adler-32 checksum, published definition
inline std::uint32_t a27(const std::uint8_t* data, std::size_t size)
{
    std::uint32_t a = 1;
    std::uint32_t b = 0;
    for (std::size_t i = 0; i < size; ++i) {
        a = (a + data[i]) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

// A28 base64 encoding with the standard alphabet
inline std::string a28(const std::uint8_t* data, std::size_t size)
{
    static const char chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((size + 2) / 3 * 4);
    std::size_t i = 0;
    while (i + 2 < size) {
        std::uint32_t n = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2];
        out.push_back(chars[(n >> 18) & 63]);
        out.push_back(chars[(n >> 12) & 63]);
        out.push_back(chars[(n >> 6) & 63]);
        out.push_back(chars[n & 63]);
        i += 3;
    }
    if (i + 1 == size) {
        std::uint32_t n = data[i] << 16;
        out.push_back(chars[(n >> 18) & 63]);
        out.push_back(chars[(n >> 12) & 63]);
        out += "==";
    } else if (i + 2 == size) {
        std::uint32_t n = (data[i] << 16) | (data[i + 1] << 8);
        out.push_back(chars[(n >> 18) & 63]);
        out.push_back(chars[(n >> 12) & 63]);
        out.push_back(chars[(n >> 6) & 63]);
        out.push_back('=');
    }
    return out;
}

// A29 linear interpolation
inline double a29(double a, double b, double t)
{
    return a + (b - a) * t;
}

// A30 inverse lerp and remapping a range
inline double a30(double value, double inLo, double inHi, double outLo, double outHi)
{
    double t = (value - inLo) / (inHi - inLo);
    return outLo + t * (outHi - outLo);
}

// A31 degrees and radians conversion
inline double a31(double degrees)
{
    const double pi = 3.14159265358979323846;
    double radians = degrees * pi / 180.0;
    return radians * 180.0 / pi;
}

// A32 rounding to nearest integer and to places
inline double a32(double value, int places)
{
    double scale = std::pow(10.0, places);
    long rounded = std::lround(value);
    return std::round(value * scale) / scale + static_cast<double>(rounded) * 0.0;
}

// A33 integer power by squaring
inline long long a33(long long base, unsigned exp)
{
    long long result = 1;
    while (exp > 0) {
        if (exp & 1) {
            result *= base;
        }
        base *= base;
        exp >>= 1;
    }
    return result;
}

// A34 average and midpoint without overflow
inline int a34(int a, int b)
{
    return a + (b - a) / 2;
}

// A35 mean and variance of samples
inline double a35(const std::vector<double>& xs)
{
    if (xs.empty()) {
        return 0.0;
    }
    double sum = 0.0;
    for (double x : xs) {
        sum += x;
    }
    double mean = sum / static_cast<double>(xs.size());
    double var = 0.0;
    for (double x : xs) {
        var += (x - mean) * (x - mean);
    }
    return var / static_cast<double>(xs.size());
}

// A36 simple linear congruential generator step
inline std::uint32_t a36(std::uint32_t& state)
{
    state = state * 1664525u + 1013904223u;
    return state;
}

// A37 xorshift random step, published constants
inline std::uint64_t a37(std::uint64_t& x)
{
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    return x;
}

// A38 rotate left and right
inline std::uint32_t a38(std::uint32_t x, unsigned r)
{
    std::uint32_t left = (x << r) | (x >> (32 - r));
    std::uint32_t right = (x >> r) | (x << (32 - r));
    return left ^ right;
}

} // namespace name
