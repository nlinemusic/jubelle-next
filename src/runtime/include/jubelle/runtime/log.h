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

} // namespace jubelle::runtime
