// Idiom-heavy code for the scanner's calibration (negative controls,
// SPEC-906-R-104 (b)): everyday C++ shapes the commons filter should absorb.
#pragma once

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace idioms {

class Track {
public:
    Track() = default;
    ~Track() = default;
    Track(const Track&) = default;
    Track& operator=(const Track&) = default;
    Track(Track&&) noexcept = default;
    Track& operator=(Track&&) noexcept = default;

    explicit Track(int number) : number_(number) {}

    int number() const { return number_; }
    void setNumber(int number) { number_ = number; }
    bool empty() const { return clips_.empty(); }
    std::size_t size() const { return clips_.size(); }
    const std::vector<int>& clips() const { return clips_; }

    bool operator==(const Track& other) const { return number_ == other.number_; }
    bool operator!=(const Track& other) const { return !(*this == other); }
    bool operator<(const Track& other) const { return number_ < other.number_; }

private:
    int number_ = 0;
    std::vector<int> clips_;
};

class Mixer {
public:
    Mixer() = default;
    ~Mixer() = default;

    explicit Mixer(int channels) : channels_(channels) {}

    int channels() const { return channels_; }
    void setChannels(int channels) { channels_ = channels; }
    bool empty() const { return gains_.empty(); }
    std::size_t size() const { return gains_.size(); }

private:
    int channels_ = 0;
    std::vector<int> gains_;
};

inline void tidy(std::vector<int>& values, int limit)
{
    for (int i = 0; i < limit; ++i) {
        values.push_back(i);
    }
    for (std::size_t i = 0; i < values.size(); ++i) {
        values[i] = 0;
    }
    for (auto& value : values) {
        value = 0;
    }
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
    auto it = std::find(values.begin(), values.end(), limit);
    if (it != values.end()) {
        values.erase(it);
    }
    if (values.empty()) {
        return;
    }
}

} // namespace idioms
