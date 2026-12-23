#pragma once

#include "jubelle/core/rational.h"
#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace jubelle::settings {

// [confirm] ARCH-R-43: one context per store, later levels override earlier ones.
enum class Level { application, profile, document, layout, session };
struct Choice {
    std::string name;
    bool operator==(const Choice&) const = default;
};
struct PathToken {
    std::string token;
    bool operator==(const PathToken&) const = default;
};
using Duration = std::chrono::nanoseconds;
using Value = std::variant<bool, std::int64_t, core::Rational, Choice, std::string,
                           Duration, PathToken>;
enum class Type { boolean, integer, rational, enumeration, string, duration, path };

struct Declaration {
    std::string key;
    Type type;
    Value initial;
    std::string label;
    std::string help;
    std::set<Level> levels;
    std::optional<Value> minimum{};
    std::optional<Value> maximum{};
    std::vector<std::string> choices{};
};

enum class Result { ok, invalidDeclaration, duplicateKey, wrongType, outOfRange,
                    invalidChoice, unknownKey, forbiddenLevel, unavailable, alreadyStarted };

// Borrows from the entry. Keep the snapshot alive while using the value.
// No source level means the schema default applies.
struct Resolution {
    const Value& value;
    std::optional<Level> source;
};

struct Entry {
    Declaration declaration;
    std::map<Level, Value> overrides;
    // Ignore levels above the one being edited. With no ceiling, resolve
    // the effective value including any session override.
    Resolution resolveThrough(Level ceiling = Level::session) const noexcept {
        auto it = overrides.upper_bound(ceiling);
        if (it == overrides.begin()) return {declaration.initial, std::nullopt};
        --it;
        return {it->second, it->first};
    }

    // Preview clearing this level and inheriting from lower levels.
    Resolution inheritedAt(Level level) const noexcept {
        auto it = overrides.lower_bound(level);
        if (it == overrides.begin()) return {declaration.initial, std::nullopt};
        --it;
        return {it->second, it->first};
    }

    const Value& resolved() const noexcept {
        return resolveThrough().value;
    }
};
struct Change {
    std::string key;
    Level level;
    std::optional<Value> value;
};

struct Snapshot {
    // Check a proposed edit without publishing or notifying. Metadata is
    // immutable, so a retained view uses the same rules as later versions.
    Result validateChange(const Change& change) const noexcept;
    std::uint64_t version = 0;
    std::map<std::string, Entry, std::less<>> entries;
};
using View = std::shared_ptr<const Snapshot>;
using Notify = void (*)(View) noexcept;
inline constexpr char detailedLogging[] = "diagnostics.detailedLogging";

class Store {
public:
    // Installs the session switch plus caller declarations, atomically and once.
    // Notifications run unlocked on writing threads. Use version to order them.
    Result start(std::span<const Declaration> extra = {}, Notify notify = nullptr) noexcept;
    View read() const noexcept;
    // nullopt removes an override and reveals the next applicable value.
    Result update(std::string_view key, Level level, const std::optional<Value>& value) noexcept;

    // Apply in order to the latest snapshot. A failed change discards the
    // entire batch. Only a net change to stored overrides publishes a version.
    Result update(std::span<const Change> changes) noexcept;

private:
    mutable std::mutex mutex_;
    View current_;
    Notify notify_ = nullptr;
};

} // namespace jubelle::settings
