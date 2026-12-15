#pragma once
#include <algorithm>
#include <cmath>
#include <array>
#include <atomic>
#include <cassert>
#include <cfenv>
#include <cstdint>
#include <memory>
#include <span>
#include <type_traits>

namespace jubelle::audio {
using Tick = std::uint64_t;
static_assert(std::atomic<Tick>::is_always_lock_free);

// RT-safe including destruction.
class AudioScope {
    unsigned previous;
    std::fenv_t environment{};
public:
    AudioScope() noexcept;
    ~AudioScope() noexcept;
    AudioScope(const AudioScope&) = delete;
    AudioScope& operator=(const AudioScope&) = delete;
};
bool environmentMatches(bool audio) noexcept; // RT-safe
void beginJob() noexcept; // any non-RT, W and E entry hook

// RT-safe, one writer and one reader. No process-local pointers in host rings.
template<class T, std::size_t N>
class Ring {
    static_assert(N && std::is_trivially_copyable_v<T>);
    std::array<T,N+1> data{};
    std::atomic<Tick> read{}, write{};
public:
    bool push(const T& item) noexcept {
        const auto i = write.load(std::memory_order_relaxed);
        const auto next = (i+1)%(N+1);
        if (next == read.load(std::memory_order_acquire)) return false;
        data[i] = item;
        write.store(next, std::memory_order_release);
        return true;
    }
    bool pop(T& item) noexcept {
        const auto i = read.load(std::memory_order_relaxed);
        if (i == write.load(std::memory_order_acquire)) return false;
        item = data[i];
        read.store((i+1)%(N+1), std::memory_order_release);
        return true;
    }
};

struct Key {
    Tick region, setup, plugins;
    bool operator==(const Key&) const = default;
};
struct Change {
    Tick revision;
    bool region, setup, plugins, unknown;
};
// W validates a contiguous history for this key. Unknown or partial fails closed.
inline bool valid(Key cached, Key current, Tick from, Tick to,
                  std::span<const Change> history) noexcept {
    if (cached != current || from > to || history.size() != to-from) return false;
    for (auto c : history)
        if (c.revision != ++from || c.region || c.setup || c.plugins || c.unknown) return false;
    return true;
}

struct Counts {
    Tick underruns, late, misses, dropped;
    bool operator==(const Counts&) const = default;
};
struct Services {
    // RT-safe monotonic nanoseconds, device or virtual render clock.
    Tick (*now)() noexcept;
    void (*warning)(Counts) noexcept; // any non-RT
};

// [confirm] SPEC-002-R-58: synthetic 48 kHz stream, one launch, host
// request/response and meter per buffer. Cover 20 ms of consumer jitter.
// One return per launch, possibly all in a single callback.
template<std::size_t Frames = 256>
class Stream {
public:
    static_assert(Frames >= 64 && Frames <= 1024);
    static constexpr std::size_t capacity = (960 + Frames-1)/Frames;
    using Buffer = std::array<float,Frames>;
    // [confirm] SPEC-002-R-183: borrowed automation, owned one-shot sample.
    struct Block {
        Tick revision;
        Buffer targets;
        struct Cache { Tick revision; Key key; Buffer pcm; };
        // W only, prepare a single buffer of an independently rendered stem.
        Buffer live{};
        Buffer cached{};
        Tick bufferIndex{};
        bool usable{};
        bool adopt(const Cache& cache, Key key, Tick index, std::span<const Change> history) noexcept {
            usable = false;
            if (!valid(cache.key,key,cache.revision,revision,history)) return false;
            cached = cache.pcm;
            bufferIndex = index;
            usable = true;
            return true;
        }
    };
    struct Sample { Buffer pcm; Tick repeats; };
    struct Packet { Tick sequence; Buffer pcm; };
    // Fresh shared memory per stream. Host consumes FIFO and replies once
    // per request in order. [confirm] SPEC-002-R-60: host polls signal.
    struct Host {
        Ring<Packet,capacity> requests, replies;
        std::atomic<Tick> signal{};
    };
private:
    Services services;
    Host* host;
    struct Retired { std::unique_ptr<const Block> block; Tick tag{}; };
    std::array<Retired,capacity> retired{};
    std::unique_ptr<const Block> current;
    std::atomic<const Block*> published{};
    static_assert(decltype(published)::is_always_lock_free);
    std::atomic<Tick> epoch{}, underruns{}, late{}, misses{}, dropped{};
    Tick lastWarning{};
    Counts reported{};
    bool warned{}, stopped{};
    Ring<Tick,capacity> starts, returns;
    Ring<float,capacity> meters;
    std::array<std::unique_ptr<const Sample>,capacity> pool{};
    struct Voice { const Sample* sample{}; Tick left{}; };
    std::array<Voice,capacity> voices{};
    float level{}, lastStem{};
    Tick previousRevision{};
    bool hadBlock{}, wasCached{};

    // RT-safe. [confirm] SPEC-002-R-56: copy envelope level, slew to
    // target by at most 1/256 per frame. Owned samples have prepared tails.
    void graph(Buffer& out) noexcept {
        const auto* block = published.load();
        const bool useCache = block && block->usable && block->bufferIndex == epoch.load();
        Tick index{};
        if (starts.pop(index)) {
            const auto* sample = pool[index].get();
            voices[index] = {sample, sample->repeats};
        }
        // [confirm] SPEC-002-R-56: use revision changes for stem replacements.
        // Fade only the boundary offset. Never slew individual PCM samples.
        const bool changed = hadBlock != (block != nullptr) || useCache != wasCached
                          || (block && previousRevision != block->revision);
        hadBlock = block != nullptr;
        previousRevision = block ? block->revision : 0;
        wasCached = useCache;
        const auto* stem = block ? (useCache ? &block->cached : &block->live) : nullptr;
        const float offset = changed ? lastStem - (stem ? stem->front() : 0.F) : 0.F;
        lastStem = stem ? stem->back() : 0.F;
        for (std::size_t i=0; i<Frames; ++i) {
            const float target = block ? block->targets[i] : 0.F;
            constexpr float step = 1.F/256;
            level += std::clamp(target-level, -step, step);
            const float weight = static_cast<float>(Frames-1-i)/static_cast<float>(Frames);
            const float sample = stem ? (*stem)[i] : 0.F;
            out[i] = level + (offset == 0.F ? sample : sample + offset*weight);
        }
        for (std::size_t i=0; i<capacity; ++i) {
            auto& v = voices[i];
            if (!v.sample) continue;
            for (std::size_t j=0; j<Frames; ++j) out[j] += v.sample->pcm[j];
            if (--v.left == 0) {
                v.sample = nullptr;
                // Each occupied slot reserves one credit until collect().
                returns.push(i);
            }
        }
    }
    // RT-safe. Snapshot previous result before announcing new work.
    void plugin(Tick seq, Buffer& out) noexcept {
        Packet result{};
        bool hit = false;
        for (std::size_t i=0; i<capacity && host->replies.pop(result); ++i) {
            if (seq && result.sequence == seq-1) { hit = true; break; }
        }
        if (host->requests.push({seq,out})) host->signal.store(seq+1);
        else ++dropped;
        if (hit) {
            for (std::size_t i=0; i<Frames; ++i) out[i] += result.pcm[i];
        } else if (seq) ++misses;
    }
public:
    // One serialized control producer, one serialized render consumer.
    // Device owner must quiesce callbacks before stop or destruction.
    explicit Stream(Services s, Host* shared = nullptr) : services(s), host(shared) {}
    Tick callbacks() const noexcept { return epoch.load(); }
    Counts counts() const noexcept { return {underruns.load(),late.load(),misses.load(),dropped.load()}; }
    bool meter(float& value) noexcept { return meters.pop(value); }
    void report(Tick now) noexcept {
        const auto c = counts();
        if (c == reported || (warned && now-lastWarning < 1000000000ULL)) return;
        reported = c;
        warned = true;
        lastWarning = now;
        services.warning(c);
    }
    std::size_t collect() noexcept {
        std::size_t freed{};
        const auto now = callbacks();
        for (auto& r : retired)
            if (r.block && now-r.tag >= 2) { r.block.reset(); ++freed; }
        Tick index{};
        while (returns.pop(index)) { pool[index].reset(); ++freed; }
        return freed;
    }
    // W, retain input for retry on pressure. Null cancels borrowed block.
    bool publish(std::unique_ptr<const Block>& next) noexcept {
        if (stopped) return false;
        for (auto& slot : retired) {
            if (slot.block) continue;
            // Sequential consistency orders removal before epoch sampling
            // and every callback acquire before its completion increment.
            published.store(next.get());
            slot = {std::move(current), callbacks()};
            current = std::move(next);
            return true;
        }
        return false;
    }
    bool launch(std::unique_ptr<const Sample>& next) noexcept {
        if (stopped || !next || !next->repeats) return false;
        for (std::size_t i=0; i<capacity; ++i) {
            if (pool[i]) continue;
            pool[i] = std::move(next);
            if (starts.push(i)) return true;
            next = std::move(pool[i]);
            return false;
        }
        return false;
    }
    // RT-safe. Offline W calls this same entry with a virtual clock.
    void render(Buffer& out, Tick deadline, bool underrun = false) noexcept {
        AudioScope scope;
        if (stopped) { out.fill(0); return; }
        graph(out);
        if (host) plugin(epoch.load(), out);
        float peak{};
        for (float value : out) peak = std::max(peak, std::abs(value));
        if (!meters.push(peak)) ++dropped;
        if (underrun) ++underruns;
        if (services.now() > deadline) ++late;
        ++epoch;
    }
    // Non-RT after device stop/join, including any offline consumer.
    void stop() noexcept {
        stopped = true;
        published.store(nullptr);
        voices = {};
        collect();
        current.reset();
        for (auto& r : retired) r.block.reset();
        for (auto& p : pool) p.reset();
    }
};
}
