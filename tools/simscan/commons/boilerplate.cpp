// Boilerplate list for the commons filter, SPEC-906-R-76 (c): common C++
// shapes written from general programming knowledge. Fingerprints of these
// token sequences are not evidence of copying.
// Each entry is a block of lines between blank lines and has fewer than
// t = 40 normalised tokens (SPEC-906-R-143); k-grams never cross entries.
#pragma once
#ifndef NAME_H
#define NAME_H
#endif

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace name {

class Name {
public:
    Name() = default;
    ~Name() = default;
    Name(const Name&) = default;
    Name& operator=(const Name&) = default;

    Name(Name&&) noexcept = default;
    Name& operator=(Name&&) noexcept = default;

    explicit Name(int value) : value_(value) {}

    int value() const { return value_; }
    void setValue(int value) { value_ = value; }
    bool empty() const { return items_.empty(); }

    std::size_t size() const { return items_.size(); }
    const std::vector<int>& items() const { return items_; }

    bool operator==(const Name& other) const { return value_ == other.value_; }

    bool operator!=(const Name& other) const { return !(*this == other); }

    bool operator<(const Name& other) const { return value_ < other.value_; }

private:
    int value_ = 0;
    std::vector<int> items_;
};

inline void loops(std::vector<int>& items, int count)
{
    for (int i = 0; i < count; ++i) {
        items.push_back(i);

    }
    for (std::size_t i = 0; i < items.size(); ++i) {
        items[i] = 0;
    }
    for (auto& item : items) {

        item = 0;
    }
    for (const auto& item : items) {
        (void)item;
    }

    for (auto it = items.begin(); it != items.end(); ++it) {
        *it = 0;
    }

    std::sort(items.begin(), items.end());

    items.erase(std::unique(items.begin(), items.end()), items.end());

    auto it = std::find(items.begin(), items.end(), count);
    if (it != items.end()) {

        items.erase(it);
    }
    if (items.empty()) {
        return;
    }
}

} // namespace name

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    return 0;
}
