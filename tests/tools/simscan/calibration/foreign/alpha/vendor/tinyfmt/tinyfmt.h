// tinyfmt: a minimal brace-placeholder formatter (invented stand-in for a
// registered third-party component, used only by the scanner's calibration).
#pragma once

#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace tinyfmt {

namespace detail {

inline void appendUntilPlaceholder(std::string& out, const char*& p)
{
    while (*p) {
        if (p[0] == '{' && p[1] == '{') {
            out += '{';
            p += 2;
        } else if (p[0] == '}' && p[1] == '}') {
            out += '}';
            p += 2;
        } else if (p[0] == '{' && p[1] == '}') {
            return;
        } else {
            out += *p++;
        }
    }
}

template <typename T>
std::string toText(const T& value)
{
    std::ostringstream os;
    os << value;
    return os.str();
}

inline std::string toText(const std::string& value)
{
    return value;
}

inline std::string toText(const char* value)
{
    return value ? std::string(value) : std::string("(null)");
}

inline std::string toText(bool value)
{
    return value ? "true" : "false";
}

inline void formatRest(std::string& out, const char*& p)
{
    appendUntilPlaceholder(out, p);
    if (*p) {
        throw std::invalid_argument("tinyfmt: more placeholders than arguments");
    }
}

template <typename First, typename... Rest>
void formatRest(std::string& out, const char*& p, First&& first, Rest&&... rest)
{
    appendUntilPlaceholder(out, p);
    if (!*p) {
        throw std::invalid_argument("tinyfmt: more arguments than placeholders");
    }
    p += 2;
    out += toText(std::forward<First>(first));
    formatRest(out, p, std::forward<Rest>(rest)...);
}

} // namespace detail

template <typename... Args>
std::string format(const char* pattern, Args&&... args)
{
    std::string out;
    const char* p = pattern;
    detail::formatRest(out, p, std::forward<Args>(args)...);
    return out;
}

template <typename... Args>
std::string format(const std::string& pattern, Args&&... args)
{
    return format(pattern.c_str(), std::forward<Args>(args)...);
}

inline std::string padLeft(const std::string& s, std::size_t width, char fill = ' ')
{
    if (s.size() >= width) {
        return s;
    }
    return std::string(width - s.size(), fill) + s;
}

inline std::string padRight(const std::string& s, std::size_t width, char fill = ' ')
{
    if (s.size() >= width) {
        return s;
    }
    return s + std::string(width - s.size(), fill);
}

inline std::string fixed(double value, int decimals)
{
    std::ostringstream os;
    os.setf(std::ios::fixed);
    os.precision(decimals);
    os << value;
    return os.str();
}

inline std::string hex(unsigned long long value, int width = 0)
{
    static const char digits[] = "0123456789abcdef";
    std::string s;
    do {
        s.insert(s.begin(), digits[value & 0xF]);
        value >>= 4;
    } while (value != 0);
    return padLeft(s, static_cast<std::size_t>(width), '0');
}

} // namespace tinyfmt
