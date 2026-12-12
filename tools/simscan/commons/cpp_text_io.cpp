// CF-002 boilerplate, R-76 (c): strings, errors, I/O
#include <cctype>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iostream>
#include <mutex>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <variant>
#include <vector>

namespace name {

// T01 trim whitespace from both ends
inline std::string t01(const std::string& s)
{
    const char* ws = " \t\r\n";
    auto first = s.find_first_not_of(ws);
    if (first == std::string::npos) {
        return {};
    }
    auto last = s.find_last_not_of(ws);
    return s.substr(first, last - first + 1);
}

// T02 trim with isspace loops
inline std::string_view t02(std::string_view s)
{
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.remove_prefix(1);
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.remove_suffix(1);
    }
    return s;
}

// T03 split on a delimiter character
inline std::vector<std::string> t03(const std::string& s, char delim)
{
    std::vector<std::string> parts;
    std::size_t start = 0;
    std::size_t pos = 0;
    while ((pos = s.find(delim, start)) != std::string::npos) {
        parts.push_back(s.substr(start, pos - start));
        start = pos + 1;
    }
    parts.push_back(s.substr(start));
    return parts;
}

// T04 split with getline on a stringstream
inline std::vector<std::string> t04(const std::string& s, char delim)
{
    std::vector<std::string> parts;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, delim)) {
        parts.push_back(item);
    }
    return parts;
}

// T05 join with a separator
inline std::string t05(const std::vector<std::string>& parts, const std::string& sep)
{
    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) {
            out += sep;
        }
        out += parts[i];
    }
    return out;
}

// T06 join with a first flag
inline std::string t06(const std::vector<std::string>& parts)
{
    std::ostringstream os;
    bool first = true;
    for (const auto& p : parts) {
        if (!first) {
            os << ", ";
        }
        os << p;
        first = false;
    }
    return os.str();
}

// T07 lower and upper case conversion
inline std::string t07(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    for (auto& c : s) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return s;
}

// T08 starts_with and ends_with written out
inline bool t08(const std::string& s, const std::string& prefix, const std::string& suffix)
{
    bool starts = s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
    bool ends = s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
    return starts && ends && s.rfind(prefix, 0) == 0;
}

// T09 replace all occurrences of a substring
inline std::string t09(std::string s, const std::string& from, const std::string& to)
{
    if (from.empty()) {
        return s;
    }
    std::size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}

// T10 parse an integer with from_chars
inline std::optional<int> t10(std::string_view s)
{
    int value = 0;
    auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), value);
    if (ec != std::errc() || ptr != s.data() + s.size()) {
        return std::nullopt;
    }
    return value;
}

// T11 parse with stoi inside try and catch
inline int t11(const std::string& s, int fallback)
{
    try {
        return std::stoi(s);
    } catch (const std::exception&) {
        return fallback;
    }
}

// T12 number to string conversions
inline std::string t12(int n, double d)
{
    std::string a = std::to_string(n);
    std::ostringstream os;
    os << d;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d", n);
    return a + os.str() + buf;
}

// T13 count characters and words
inline int t13(const std::string& s, char c)
{
    int n = 0;
    for (char ch : s) {
        if (ch == c) {
            ++n;
        }
    }
    return n + static_cast<int>(std::count(s.begin(), s.end(), c));
}

// T14 character class tests
inline bool t14(char c)
{
    unsigned char u = static_cast<unsigned char>(c);
    return std::isalpha(u) || std::isdigit(u) || std::isalnum(u) || c == '_';
}

// T15 throw with a message
inline void t15(bool ok, const std::string& what)
{
    if (!ok) {
        throw std::runtime_error(what);
    }
    if (what.empty()) {
        throw std::invalid_argument("empty");
    }
}

// T16 catch standard exceptions and report
inline int t16()
{
    try {
        t15(true, "x");
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    } catch (...) {
        std::cerr << "unknown error\n";
        return 1;
    }
    return 0;
}

// T17 custom exception deriving from runtime_error
class Error : public std::runtime_error {
public:
    explicit Error(const std::string& message) : std::runtime_error(message) {}
};

// T18 read a whole file into a string
inline std::string t18(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return {};
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// T19 read file with istreambuf_iterator
inline std::string t19(const std::string& path)
{
    std::ifstream in(path);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// T20 read lines with getline
inline std::vector<std::string> t20(const std::string& path)
{
    std::vector<std::string> lines;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        lines.push_back(line);
    }
    return lines;
}

// T21 write a string to a file
inline bool t21(const std::string& path, const std::string& text)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        return false;
    }
    out << text;
    return static_cast<bool>(out);
}

// T22 read binary file into byte vector
inline std::vector<char> t22(const std::string& path)
{
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    std::streamsize size = in.tellg();
    in.seekg(0, std::ios::beg);
    std::vector<char> buffer(static_cast<std::size_t>(size > 0 ? size : 0));
    in.read(buffer.data(), size);
    return buffer;
}

// T23 C stdio open, read and close
inline long t23(const char* path)
{
    FILE* f = std::fopen(path, "rb");
    if (!f) {
        return -1;
    }
    std::fseek(f, 0, SEEK_END);
    long size = std::ftell(f);
    std::fclose(f);
    return size;
}

// T24 command-line argument loop
inline int t24(int argc, char** argv)
{
    bool verbose = false;
    std::vector<std::string> files;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-v" || arg == "--verbose") {
            verbose = true;
        } else if (arg == "-h" || arg == "--help") {
            return 0;
        } else {
            files.push_back(arg);
        }
    }
    return verbose ? static_cast<int>(files.size()) : EXIT_SUCCESS;
}

// T25 start threads and join them
inline void t25(int count)
{
    std::vector<std::thread> threads;
    for (int i = 0; i < count; ++i) {
        threads.emplace_back([i] { (void)i; });
    }
    for (auto& t : threads) {
        t.join();
    }
}

// T26 condition variable wait with predicate
class Queue {
public:
    void push(int value)
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            items_.push_back(value);
        }
        cv_.notify_one();
    }
    int pop()
    {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this] { return !items_.empty(); });
        int value = items_.front();
        items_.erase(items_.begin());
        return value;
    }

private:
    std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<int> items_;
};

// T27 elapsed time with steady_clock
inline long long t27()
{
    auto start = std::chrono::steady_clock::now();
    auto end = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
}

// T28 sleep for a duration
inline void t28()
{
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
}

// T29 visit a variant with overloaded lambdas
template <class... Ts>
struct overloaded : Ts... {
    using Ts::operator()...;
};
template <class... Ts>
overloaded(Ts...) -> overloaded<Ts...>;

inline int t29(const std::variant<int, std::string>& v)
{
    return std::visit(overloaded{[](int i) { return i; }, [](const std::string& s) { return static_cast<int>(s.size()); }}, v);
}

// T30 holds_alternative and get_if on variants
inline int t30(const std::variant<int, double>& v)
{
    if (std::holds_alternative<int>(v)) {
        return std::get<int>(v);
    }
    if (const double* d = std::get_if<double>(&v)) {
        return static_cast<int>(*d);
    }
    return 0;
}

// T31 enum class with switch to string
enum class Kind { None, First, Second };

inline const char* t31(Kind kind)
{
    switch (kind) {
    case Kind::None:
        return "none";
    case Kind::First:
        return "first";
    case Kind::Second:
        return "second";
    }
    return "unknown";
}

// T32 enum to underlying integer and back
inline Kind t32(Kind kind)
{
    auto n = static_cast<int>(kind);
    return static_cast<Kind>(n);
}

// T33 switch with fallthrough default
inline int t33(int code)
{
    switch (code) {
    case 0:
        return 10;
    case 1:
    case 2:
        return 20;
    default:
        break;
    }
    return 0;
}

// T34 static_assert on sizes and traits
static_assert(sizeof(int) >= 4, "int too small");
static_assert(std::is_trivially_copyable_v<int>);

// T35 generic template max function
template <typename T>
const T& t35(const T& a, const T& b)
{
    return (a < b) ? b : a;
}

// T36 printing a container to a stream
inline std::ostream& t36(std::ostream& os, const std::vector<int>& items)
{
    os << '[';
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i) {
            os << ", ";
        }
        os << items[i];
    }
    return os << ']';
}

// T37 stream output operator for a struct
struct Size {
    int w = 0;
    int h = 0;
};

inline std::ostream& operator<<(std::ostream& os, const Size& s)
{
    return os << s.w << 'x' << s.h;
}

// T38 environment variable with fallback
inline std::string t38(const char* key, const std::string& fallback)
{
    const char* v = std::getenv(key);
    return v ? std::string(v) : fallback;
}

// T39 main with try and exit codes
int main(int argc, char* argv[])
{
    try {
        return t24(argc, argv);
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }
}

} // namespace name
