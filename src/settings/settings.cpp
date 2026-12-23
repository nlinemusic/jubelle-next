#include "jubelle/settings/settings.h"
#include <algorithm>
#include <limits>

namespace jubelle::settings {
namespace {
bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n\f\v") == std::string::npos;
}

template<class T>
bool outside(const Declaration& d, const T& value) {
    return (d.minimum && value < std::get<T>(*d.minimum)) ||
           (d.maximum && value > std::get<T>(*d.maximum));
}

Result validate(const Declaration& d, const Value& value) {
    if (value.valueless_by_exception() || value.index() != static_cast<std::size_t>(d.type))
        return Result::wrongType;
    bool rejected = false;
    switch (d.type) {
    case Type::enumeration:
        if (std::find(d.choices.begin(), d.choices.end(), std::get<Choice>(value).name)
            == d.choices.end()) return Result::invalidChoice;
        break;
    case Type::integer: rejected = outside(d, std::get<std::int64_t>(value)); break;
    case Type::rational: rejected = outside(d, std::get<core::Rational>(value)); break;
    case Type::duration: rejected = outside(d, std::get<Duration>(value)); break;
    case Type::path:
    case Type::string:
    case Type::boolean: break;
    }
    return rejected ? Result::outOfRange : Result::ok;
}

Result install(Snapshot& state, const Declaration& d) {
    if (d.key.empty() || d.key.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") != std::string::npos ||
        blank(d.label) || blank(d.help) || d.levels.empty() ||
        *d.levels.begin() < Level::application || *d.levels.rbegin() > Level::session)
        return Result::invalidDeclaration;
    if ((d.type == Type::enumeration) != !d.choices.empty())
        return Result::invalidDeclaration;
    std::set<std::string_view> unique;
    for (const auto& name : d.choices)
        if (blank(name) || !unique.insert(name).second) return Result::invalidDeclaration;
    if (d.minimum || d.maximum) {
        if (d.type != Type::integer && d.type != Type::duration && d.type != Type::rational)
            return Result::invalidDeclaration;
        for (const auto* bound : {&d.minimum, &d.maximum})
            if (*bound && (*bound)->index() != static_cast<std::size_t>(d.type))
                return Result::wrongType;
    }
    // A valid default is also a witness that the inclusive range is nonempty.
    const auto result = validate(d, d.initial);
    if (result != Result::ok) return result;
    return state.entries.emplace(d.key, Entry{d, {}}).second ? Result::ok : Result::duplicateKey;
}
} // namespace

Result Snapshot::validateChange(const Change& change) const noexcept try {
    const auto it = entries.find(change.key);
    if (it == entries.end()) return Result::unknownKey;
    const auto& declaration = it->second.declaration;
    if (!declaration.levels.contains(change.level)) return Result::forbiddenLevel;
    return change.value ? validate(declaration, *change.value) : Result::ok;
} catch (...) { return Result::unavailable; }

Result Store::start(std::span<const Declaration> extra, Notify notify) noexcept try {
    auto state = std::make_shared<Snapshot>();
    auto result = install(*state, {detailedLogging, Type::boolean, false,
        "Write debug messages to the log for this session", "help:diagnostics",
        {Level::session}});
    if (result != Result::ok) return result;
    for (const auto& d : extra) {
        result = install(*state, d);
        if (result != Result::ok) return result;
    }
    std::lock_guard lock(mutex_);
    if (current_) return Result::alreadyStarted;
    current_ = std::move(state);
    notify_ = notify;
    return Result::ok;
} catch (...) { return Result::unavailable; }

View Store::read() const noexcept try {
    std::lock_guard lock(mutex_);
    return current_;
} catch (...) { return {}; }

Result Store::update(std::string_view key, Level level,
                     const std::optional<Value>& value) noexcept try {
    const Change change{std::string(key), level, value};
    return update({&change, 1});
} catch (...) { return Result::unavailable; }

Result Store::update(std::span<const Change> changes) noexcept try {
    std::unique_lock lock(mutex_);
    if (!current_) return Result::unavailable;
    if (changes.empty()) return Result::ok;
    // Stage only touched keys. Validate every edit even when a later
    // edit supersedes it. Rejected and unchanged batches avoid a full copy.
    std::map<std::string, std::map<Level, Value>> staged;
    for (const auto& change : changes) {
        const auto result = current_->validateChange(change);
        if (result != Result::ok) return result;
        const auto& [key, level, value] = change;
        auto& overrides = staged.try_emplace(key, current_->entries.at(key).overrides).first->second;
        if (value) overrides.insert_or_assign(level, *value);
        else overrides.erase(level);
    }
    const auto differs = [&](const auto& item) {
        return item.second != current_->entries.at(item.first).overrides;
    };
    if (std::none_of(staged.begin(), staged.end(), differs)) return Result::ok;
    if (current_->version == std::numeric_limits<std::uint64_t>::max())
        return Result::unavailable;
    auto next = std::make_shared<Snapshot>(*current_);
    for (auto& [key, overrides] : staged)
        next->entries.at(key).overrides = std::move(overrides);
    ++next->version;
    current_ = next;
    const auto callback = notify_;
    lock.unlock();
    if (callback) callback(std::move(next));
    return Result::ok;
} catch (...) { return Result::unavailable; }

} // namespace jubelle::settings
