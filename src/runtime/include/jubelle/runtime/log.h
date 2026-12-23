#pragma once

#include <jubelle/platform/clock.h>
#include <array>
#include <concepts>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string_view>
#include <vector>

namespace jubelle::runtime {
enum class Level { Fatal, Error, Warning, Info, Debug
#if JUBELLE_DEV_LOG
    , Trace
#endif
};

enum class SensitiveKind { title, name, path, text, user, audio, midi, thirdParty, plugin };
class Sensitive {
    SensitiveKind kind_;
public:
    // Deliberately store no reference, digest, length or copy of the input.
    explicit Sensitive(SensitiveKind kind, std::string_view) noexcept : kind_(kind) {}
    SensitiveKind kind() const noexcept { return kind_; }
};

enum class Root { appData, projects, documents, temp, install, other };
class PathToken {
    friend class Paths;
    Root root_;
    std::uint64_t id_;
    unsigned extension_;
    PathToken(Root r, std::uint64_t id, unsigned ext) : root_(r), id_(id), extension_(ext) {}
public:
    Root root() const noexcept { return root_; }
    std::uint64_t id() const noexcept { return id_; }
    std::string_view extension() const noexcept;
};

// One per session. Prepare tokens on the owning IO lane, outside logging calls.
class Paths {
    std::map<std::filesystem::path, PathToken> files_;
public:
    // May report allocation failure via std::bad_alloc.
    PathToken token(Root, const std::filesystem::path&);
};

enum class Key { fatal, failure, stall, revision, details, opened, library, plugin,
#if JUBELLE_DEV_LOG
    trace,
#endif
    dropout, gap, repeated, count };
enum class Type { number, sensitive, path };
struct Message {
    std::string_view module, key;
    Level level;
    std::string_view parameter;
    Type type;
    std::string_view english;
};
inline constexpr Message registry[] = {
    {"runtime","fatal",Level::Fatal,"code",Type::number,"Fatal error {code}"},
    {"runtime","failure",Level::Error,"code",Type::number,"Operation failed {code}"},
    {"runtime","stall",Level::Warning,"ms",Type::number,"Stalled for {ms} ms"},
    {"runtime","revision",Level::Info,"revision",Type::number,"Published revision {revision}"},
    {"runtime","details",Level::Debug,"value",Type::sensitive,"Details {value}"},
    {"runtime","opened",Level::Info,"file",Type::path,"Opened {file}"},
    {"runtime","library",Level::Warning,"message",Type::sensitive,"Library reported {message}"},
    // [confirm] SPEC-002-R-103: redact all plug-in info pending Q-05.
    {"runtime","plugin",Level::Info,"plugin",Type::sensitive,"Loaded {plugin}"},
#if JUBELLE_DEV_LOG
    {"runtime","trace",Level::Trace,"step",Type::number,"Step {step}"},
#endif
    {"audio","dropout",Level::Warning,"frames",Type::number,"Missed {frames} frames"},
    {"runtime","gap",Level::Warning,"ms",Type::number,"Log unavailable for {ms} ms"},
    {"runtime","repeated",Level::Info,"count",Type::number,"Repeated {count} times"}
};
constexpr auto index(Key k) noexcept { return static_cast<std::size_t>(k); }
static_assert([] {
    if (std::size(registry) != index(Key::count)) return false;
    for (auto& m : registry) {
        if (m.key.empty() || m.module.empty() || m.parameter.empty() || m.english.empty()
            || m.type < Type::number || m.type > Type::path) return false;
        for (auto& other : registry)
            if (&m != &other && m.key == other.key) return false;
    }
    return true;
}());

template<Key K, class T>
concept Argument = index(K) < index(Key::dropout) &&
    ((registry[index(K)].type == Type::number && std::same_as<T,std::uint64_t>) ||
     (registry[index(K)].type == Type::sensitive && std::same_as<T,Sensitive>) ||
     (registry[index(K)].type == Type::path && std::same_as<T,PathToken>));

// All methods run serially on LOG, except synchronous Fatal on the dying
// thread. append and flush must not allocate. Open creates a fresh segment.
struct LogFiles {
    virtual ~LogFiles() = default;
    virtual bool open(std::int64_t utcMs) noexcept = 0;
    virtual bool append(std::string_view line) noexcept = 0;
    virtual bool flush() noexcept = 0;
    virtual void close() noexcept = 0;
};

// The host supplies its trusted local, private app-data directory, never a
// document location. Returns null on allocation failure.
std::unique_ptr<LogFiles> localFiles(const std::filesystem::path&) noexcept;

class Logger {
    struct State;
    std::unique_ptr<State> s_;
    explicit Logger(State*) noexcept;
    void submit(Key, std::uint64_t, const PathToken*) noexcept;
public:
    static constexpr unsigned capacity = 256;
    static constexpr unsigned rtCapacity = 1024;
    // Inputs outlive the session. Null on allocation failure.
    static std::unique_ptr<Logger> create(platform::Clock&, LogFiles&) noexcept;
    ~Logger();
    // Either start the platform LOG thread or call drain periodically from
    // housekeeping (single-thread mode/tests). Stop producers before teardown.
    bool start() noexcept;
    void drain() noexcept;
    void detailed(bool) noexcept;
    template<Key K, class T> requires Argument<K,T>
    void write(T value) noexcept {
        if constexpr (std::same_as<T,PathToken>) submit(K,value.id(),&value);
        else if constexpr (std::same_as<T,Sensitive>)
            submit(K,static_cast<unsigned>(value.kind()),nullptr);
        else submit(K,value,nullptr);
    }
    // One RT producer. Allow one drop-out event per buffer, up to 1024
    // callbacks between drain passes. Excess is explicitly reported.
    void rtDropout(std::uint64_t epoch, std::uint64_t frames) noexcept;
    std::uint64_t dropped() const noexcept;
    // First Fatal line, synchronously published even if LOG is blocked.
    // Immutable after publication, valid until the end of the session.
    std::string_view fatalRecord() const noexcept;
    // For report preparation off E/RT. Empty on allocation failure.
    std::vector<std::string> recent(unsigned limit = 200) const noexcept;
#if JUBELLE_DEV_LOG
    void console(bool enabled) noexcept;
#endif
};
} // namespace jubelle::runtime
