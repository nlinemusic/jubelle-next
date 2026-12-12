// CF-002 boilerplate, R-76 (c): sort, compare, hash
#include <algorithm>
#include <cmath>
#include <compare>
#include <cstddef>
#include <functional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace name {

struct Item {
    int key = 0;
    int rank = 0;
    std::string label;
};

// S01 sort with a lambda on one member
inline void s01(std::vector<Item>& items)
{
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.key < b.key; });
}

// S02 sort descending with greater
inline void s02(std::vector<int>& items)
{
    std::sort(items.begin(), items.end(), std::greater<int>());
    std::sort(items.rbegin(), items.rend());
}

// S03 stable sort keeping equal order
inline void s03(std::vector<Item>& items)
{
    std::stable_sort(items.begin(), items.end(), [](const Item& lhs, const Item& rhs) {
        return lhs.rank < rhs.rank;
    });
}

// S04 sort by several keys using std::tie
inline void s04(std::vector<Item>& items)
{
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        return std::tie(a.key, a.rank, a.label) < std::tie(b.key, b.rank, b.label);
    });
}

// S05 sort by several keys, written out
inline bool s05(const Item& a, const Item& b)
{
    if (a.key != b.key) {
        return a.key < b.key;
    }
    if (a.rank != b.rank) {
        return a.rank < b.rank;
    }
    return a.label < b.label;
}

// S06 comparison operators through std::tie
struct Pair {
    int first = 0;
    int second = 0;

    bool operator<(const Pair& other) const { return std::tie(first, second) < std::tie(other.first, other.second); }
    bool operator==(const Pair& other) const { return first == other.first && second == other.second; }
    bool operator!=(const Pair& other) const { return !(*this == other); }
    bool operator>(const Pair& other) const { return other < *this; }
    bool operator<=(const Pair& other) const { return !(other < *this); }
    bool operator>=(const Pair& other) const { return !(*this < other); }
};

// S07 defaulted three-way comparison
struct Point {
    int x = 0;
    int y = 0;

    auto operator<=>(const Point&) const = default;
    bool operator==(const Point&) const = default;
};

// S08 free comparison operators as friends
class Value {
public:
    explicit Value(int v) : v_(v) {}
    friend bool operator==(const Value& a, const Value& b) { return a.v_ == b.v_; }
    friend bool operator<(const Value& a, const Value& b) { return a.v_ < b.v_; }

private:
    int v_;
};

// S09 comparator function object
struct ByKey {
    bool operator()(const Item& a, const Item& b) const { return a.key < b.key; }
};

// S10 partial_sort and nth_element for top values
inline int s10(std::vector<int>& items, std::size_t n)
{
    if (n == 0 || n > items.size()) {
        return 0;
    }
    std::partial_sort(items.begin(), items.begin() + static_cast<std::ptrdiff_t>(n), items.end());
    std::nth_element(items.begin(), items.begin() + static_cast<std::ptrdiff_t>(n - 1), items.end());
    return items[n - 1];
}

// S11 sort then unique to deduplicate
inline void s11(std::vector<int>& items)
{
    std::sort(items.begin(), items.end());
    auto last = std::unique(items.begin(), items.end());
    items.erase(last, items.end());
}

// S12 is_sorted and sorted check loop
inline bool s12(const std::vector<int>& items)
{
    if (!std::is_sorted(items.begin(), items.end())) {
        return false;
    }
    for (std::size_t i = 1; i < items.size(); ++i) {
        if (items[i] < items[i - 1]) {
            return false;
        }
    }
    return true;
}

// S13 floating point compare with tolerance
inline bool s13(double a, double b, double eps = 1e-9)
{
    return std::fabs(a - b) <= eps * std::max({1.0, std::fabs(a), std::fabs(b)});
}

// S14 absolute tolerance compare
inline bool s14(double a, double b)
{
    return std::abs(a - b) < 1e-6;
}

// S15 hash combine, the common golden-ratio form
inline void s15(std::size_t& seed, std::size_t value)
{
    seed ^= value + 0x9e3779b9 + (seed << 6) + (seed >> 2);
}

// S16 hash of a struct from member hashes
struct PointHash {
    std::size_t operator()(const Point& p) const
    {
        std::size_t h = std::hash<int>{}(p.x);
        s15(h, std::hash<int>{}(p.y));
        return h;
    }
};

// S17 member swap and free swap
class Buffer {
public:
    void swap(Buffer& other) noexcept
    {
        using std::swap;
        swap(data_, other.data_);
        swap(size_, other.size_);
    }
    friend void swap(Buffer& a, Buffer& b) noexcept { a.swap(b); }

private:
    int* data_ = nullptr;
    std::size_t size_ = 0;
};

// S18 manual swap through a temporary
inline void s18(int& a, int& b)
{
    int tmp = a;
    a = b;
    b = tmp;
}

// S19 standard min, max and clamp
inline int s19(int value, int lo, int hi)
{
    int a = std::min(value, hi);
    int b = std::max(a, lo);
    return std::clamp(b, lo, hi);
}

// S20 compare returning minus one, zero or one
inline int s20(int a, int b)
{
    if (a < b) {
        return -1;
    }
    if (a > b) {
        return 1;
    }
    return 0;
}

// S21 compare as difference of booleans
inline int s21(int a, int b)
{
    return (a > b) - (a < b);
}

// S22 case-insensitive string compare
inline bool s22(const std::string& a, const std::string& b)
{
    return a.size() == b.size()
           && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
                  return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
              });
}

// S23 lexicographical compare of two ranges
inline bool s23(const std::vector<int>& a, const std::vector<int>& b)
{
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end());
}

// S24 equality of two ranges
inline bool s24(const std::vector<int>& a, const std::vector<int>& b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin());
}

// S25 insertion sort, the textbook form
inline void s25(std::vector<int>& items)
{
    for (std::size_t i = 1; i < items.size(); ++i) {
        int key = items[i];
        std::size_t j = i;
        while (j > 0 && items[j - 1] > key) {
            items[j] = items[j - 1];
            --j;
        }
        items[j] = key;
    }
}

// S26 sorting an index permutation by values
inline std::vector<std::size_t> s26(const std::vector<int>& values)
{
    std::vector<std::size_t> order(values.size());
    for (std::size_t i = 0; i < order.size(); ++i) {
        order[i] = i;
    }
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return values[a] < values[b]; });
    return order;
}

} // namespace name
