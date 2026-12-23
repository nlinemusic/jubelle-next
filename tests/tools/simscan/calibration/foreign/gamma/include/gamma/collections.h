// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Small containers of the pseudo-gamma code base: a fixed ring, a set of
// half-open intervals, disjoint sets, an addressable heap and a string pool.

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace pgam {

// Fixed-capacity ring. When full, push either refuses (returns false) or
// drops the oldest item, as chosen at construction. Index 0 is the oldest.
template <typename T>
class Ring {
public:
    Ring(std::size_t capacity, bool overwrite)
        : slots_(capacity), overwrite_(overwrite)
    {
        if (capacity == 0) {
            throw std::invalid_argument("ring capacity must be positive");
        }
    }

    bool push(const T& v)
    {
        if (count_ == slots_.size()) {
            if (!overwrite_) {
                return false;
            }
            slots_[head_] = v;
            head_ = (head_ + 1) % slots_.size();
            ++dropped_;
            return true;
        }
        slots_[(head_ + count_) % slots_.size()] = v;
        ++count_;
        return true;
    }

    std::optional<T> pop()
    {
        if (count_ == 0) {
            return std::nullopt;
        }
        T v = slots_[head_];
        head_ = (head_ + 1) % slots_.size();
        --count_;
        return v;
    }

    const T& at(std::size_t i) const
    {
        if (i >= count_) {
            throw std::out_of_range("ring index");
        }
        return slots_[(head_ + i) % slots_.size()];
    }

    std::size_t size() const { return count_; }
    std::size_t dropped() const { return dropped_; }

private:
    std::vector<T> slots_;
    std::size_t head_ = 0;
    std::size_t count_ = 0;
    std::size_t dropped_ = 0;
    bool overwrite_;
};

// A set of integers kept as sorted, disjoint, non-touching half-open spans.
class SpanSet {
public:
    void add(long lo, long hi)
    {
        if (lo >= hi) {
            return;
        }
        std::vector<std::pair<long, long>> out;
        out.reserve(spans_.size() + 1);
        bool placed = false;
        for (const auto& s : spans_) {
            if (s.second < lo) {
                out.push_back(s);
            } else if (s.first > hi) {
                if (!placed) {
                    out.emplace_back(lo, hi);
                    placed = true;
                }
                out.push_back(s);
            } else {
                lo = std::min(lo, s.first);
                hi = std::max(hi, s.second);
            }
        }
        if (!placed) {
            out.emplace_back(lo, hi);
        }
        spans_.swap(out);
    }

    void remove(long lo, long hi)
    {
        if (lo >= hi) {
            return;
        }
        std::vector<std::pair<long, long>> out;
        for (const auto& s : spans_) {
            if (s.second <= lo || s.first >= hi) {
                out.push_back(s);
                continue;
            }
            if (s.first < lo) {
                out.emplace_back(s.first, lo);
            }
            if (s.second > hi) {
                out.emplace_back(hi, s.second);
            }
        }
        spans_.swap(out);
    }

    bool contains(long v) const
    {
        std::size_t a = 0;
        std::size_t b = spans_.size();
        while (a < b) {
            std::size_t m = (a + b) / 2;
            if (spans_[m].second <= v) {
                a = m + 1;
            } else {
                b = m;
            }
        }
        return a < spans_.size() && spans_[a].first <= v;
    }

    long total() const
    {
        long t = 0;
        for (const auto& s : spans_) {
            t += s.second - s.first;
        }
        return t;
    }

    const std::vector<std::pair<long, long>>& spans() const { return spans_; }

private:
    std::vector<std::pair<long, long>> spans_;
};

// Disjoint sets over 0..n-1: join by size (the larger set's root stays root;
// equal sizes keep the lower root), lookups shorten paths by halving.
class Groups {
public:
    explicit Groups(std::size_t n) : parent_(n), size_(n, 1), groups_(n)
    {
        for (std::size_t i = 0; i < n; ++i) {
            parent_[i] = i;
        }
    }

    std::size_t find(std::size_t x)
    {
        while (parent_[x] != x) {
            parent_[x] = parent_[parent_[x]];
            x = parent_[x];
        }
        return x;
    }

    bool join(std::size_t a, std::size_t b)
    {
        std::size_t ra = find(a);
        std::size_t rb = find(b);
        if (ra == rb) {
            return false;
        }
        if (size_[ra] < size_[rb] || (size_[ra] == size_[rb] && rb < ra)) {
            std::swap(ra, rb);
        }
        parent_[rb] = ra;
        size_[ra] += size_[rb];
        --groups_;
        return true;
    }

    std::size_t groupSize(std::size_t x) { return size_[find(x)]; }
    std::size_t groupCount() const { return groups_; }

private:
    std::vector<std::size_t> parent_;
    std::vector<std::size_t> size_;
    std::size_t groups_;
};

// Min-heap of (priority, id) with lookup by id, so a priority can be changed
// in place. Equal priorities pop the smaller id first.
class KeyedHeap {
public:
    bool contains(std::uint32_t id) const { return where_.count(id) != 0; }
    bool empty() const { return items_.empty(); }
    std::size_t size() const { return items_.size(); }

    void set(std::uint32_t id, double priority)
    {
        auto it = where_.find(id);
        if (it == where_.end()) {
            items_.push_back({priority, id});
            where_[id] = items_.size() - 1;
            up(items_.size() - 1);
            return;
        }
        std::size_t i = it->second;
        double old = items_[i].first;
        items_[i].first = priority;
        if (priority < old) {
            up(i);
        } else {
            down(i);
        }
    }

    std::pair<double, std::uint32_t> pop()
    {
        if (items_.empty()) {
            throw std::out_of_range("heap is empty");
        }
        auto top = items_.front();
        removeAt(0);
        return top;
    }

    bool erase(std::uint32_t id)
    {
        auto it = where_.find(id);
        if (it == where_.end()) {
            return false;
        }
        removeAt(it->second);
        return true;
    }

private:
    bool less(std::size_t a, std::size_t b) const
    {
        if (items_[a].first != items_[b].first) {
            return items_[a].first < items_[b].first;
        }
        return items_[a].second < items_[b].second;
    }

    void swapAt(std::size_t a, std::size_t b)
    {
        std::swap(items_[a], items_[b]);
        where_[items_[a].second] = a;
        where_[items_[b].second] = b;
    }

    void up(std::size_t i)
    {
        while (i > 0) {
            std::size_t p = (i - 1) / 2;
            if (!less(i, p)) {
                break;
            }
            swapAt(i, p);
            i = p;
        }
    }

    void down(std::size_t i)
    {
        for (;;) {
            std::size_t l = 2 * i + 1;
            std::size_t r = l + 1;
            std::size_t m = i;
            if (l < items_.size() && less(l, m)) {
                m = l;
            }
            if (r < items_.size() && less(r, m)) {
                m = r;
            }
            if (m == i) {
                return;
            }
            swapAt(i, m);
            i = m;
        }
    }

    void removeAt(std::size_t i)
    {
        std::uint32_t id = items_[i].second;
        std::size_t last = items_.size() - 1;
        if (i != last) {
            swapAt(i, last);
        }
        items_.pop_back();
        where_.erase(id);
        if (i < items_.size()) {
            up(i);
            down(i);
        }
    }

    std::vector<std::pair<double, std::uint32_t>> items_;
    std::unordered_map<std::uint32_t, std::size_t> where_;
};

// Interning pool: each distinct string gets a small id in order of first
// appearance, starting at 1; id 0 means "none". Ids stay valid for the
// pool's lifetime.
class NamePool {
public:
    std::uint32_t intern(const std::string& s)
    {
        auto it = ids_.find(s);
        if (it != ids_.end()) {
            return it->second;
        }
        names_.push_back(s);
        std::uint32_t id = static_cast<std::uint32_t>(names_.size());
        ids_.emplace(s, id);
        return id;
    }

    std::uint32_t lookup(const std::string& s) const
    {
        auto it = ids_.find(s);
        return it == ids_.end() ? 0u : it->second;
    }

    const std::string& name(std::uint32_t id) const
    {
        if (id == 0 || id > names_.size()) {
            throw std::out_of_range("unknown name id");
        }
        return names_[id - 1];
    }

    std::size_t size() const { return names_.size(); }

private:
    std::vector<std::string> names_;
    std::unordered_map<std::string, std::uint32_t> ids_;
};

} // namespace pgam
