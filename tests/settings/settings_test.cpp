#include "jubelle/settings/settings.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <thread>

using namespace jubelle::settings;
using jubelle::core::Rational;
namespace {
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "failed line %d: %s\n", \
    __LINE__, #expr); std::abort(); } } while (false)

View notified;
void session() {
    Store store;
    CHECK(store.start({}, [](View v) noexcept { notified = v; }) == Result::ok);
    CHECK(store.update(detailedLogging, Level::profile, true) == Result::forbiddenLevel);
    CHECK(!notified);
    CHECK(store.update(detailedLogging, Level::session, true) == Result::ok);
    CHECK(notified == store.read());
    CHECK(std::get<bool>(notified->entries.at(detailedLogging).resolved()));
    Store restarted;
    CHECK(restarted.start() == Result::ok);
    CHECK(!std::get<bool>(restarted.read()->entries.at(detailedLogging).resolved()));
}

std::atomic<int> notifications{0};
void nestedNotification() {
    static Store store;
    const Declaration setting{"n", Type::integer, 0, "Number", "#n",
                              {Level::application, Level::layout}};
    CHECK(store.start({&setting, 1}, [](View view) noexcept {
        CHECK(store.read() == view);
        if (view->version == 1) {
            // Store a hidden override from the callback. The triggering view
            // must remain unchanged even after the nested publication.
            CHECK(store.update("n", Level::application, 3) == Result::ok);
            CHECK(view->entries.at("n").overrides.size() == 1);
        }
    }) == Result::ok);
    CHECK(store.update("n", Level::layout, 7) == Result::ok);
    const auto both = store.read();
    CHECK(both->version == 2);
    const auto& entry = both->entries.at("n");
    CHECK(entry.resolveThrough().source == Level::layout);
    CHECK(entry.resolveThrough(Level::document).source == Level::application);
    CHECK(entry.resolveThrough(Level::application).source == Level::application);
    const auto fallback = entry.inheritedAt(Level::layout);
    CHECK(fallback.source == Level::application);
    CHECK(std::get<std::int64_t>(fallback.value) == 3);
    CHECK(!entry.inheritedAt(Level::application).source);
    CHECK(std::get<std::int64_t>(entry.inheritedAt(Level::application).value) == 0);
    CHECK(store.read() == both);
    CHECK(std::get<std::int64_t>(both->entries.at("n").resolved()) == 7);
    CHECK(store.update("n", Level::layout, std::nullopt) == Result::ok);
    CHECK(store.read()->entries.at("n").resolved() == fallback.value);
    CHECK(entry.resolveThrough().source == Level::layout);
    CHECK(store.update("n", Level::layout, 3) == Result::ok);
    CHECK(store.read()->entries.at("n").resolveThrough().source == Level::layout);
}

// ARCH-R-43: check every subset of overrides against a low-to-high scan.
void overrideCombinations() {
    constexpr Level levels[]{Level::application, Level::profile, Level::document,
                             Level::layout, Level::session};
    Store store;
    const Declaration d{"n", Type::integer, 0, "Number", "#n",
                        {std::begin(levels), std::end(levels)}};
    CHECK(store.start({&d, 1}) == Result::ok);
    for (unsigned mask = 0; mask < (1U << std::size(levels)); ++mask) {
        std::vector<Change> changes;
        unsigned bit = 1;
        for (auto level : levels) {
            Change change{"n", level, std::nullopt};
            if (mask & bit) change.value = static_cast<std::int64_t>(bit);
            changes.push_back(change);
            bit <<= 1;
        }
        CHECK(store.update(changes) == Result::ok);
        const auto snapshot = store.read();
        const auto& entry = snapshot->entries.at("n");
        std::optional<Level> source;
        std::int64_t expected = 0;
        bit = 1;
        for (auto level : levels) {
            const auto inherited = entry.inheritedAt(level);
            CHECK(inherited.source == source);
            CHECK(std::get<std::int64_t>(inherited.value) == expected);
            if (mask & bit) {
                source = level;
                expected = bit;
            }
            const auto effective = entry.resolveThrough(level);
            CHECK(effective.source == source);
            CHECK(std::get<std::int64_t>(effective.value) == expected);
            bit <<= 1;
        }
        CHECK(std::get<std::int64_t>(entry.resolved()) == expected);
    }
}

void batch() {
    overrideCombinations();
    nestedNotification();
    constexpr auto app = Level::application;
    const Declaration declarations[]{
        {"left", Type::integer, 0, "Left", "#left", {app}, 0, 500},
        {"right", Type::integer, 0, "Right", "#right", {app}},
        {"other", Type::integer, 0, "Other", "#other", {app}}};
    Store store;
    CHECK(store.start(declarations, [](View view) noexcept {
        CHECK(std::get<std::int64_t>(view->entries.at("left").resolved()) ==
              std::get<std::int64_t>(view->entries.at("right").resolved()));
        ++notifications;
    }) == Result::ok);
    const Change pair[]{{"left", app, 2}, {"right", app, 2}};
    CHECK(store.update(pair) == Result::ok);
    const auto before = store.read();
    CHECK(before->version == 1 && notifications == 1);
    CHECK(store.update("left", app, 2) == Result::ok);
    const Change cancel[]{{"left", app, 3}, {"right", app, std::nullopt},
                          {"left", app, 2}, {"right", app, 2}};
    CHECK(store.update(cancel) == Result::ok);
    CHECK(store.read() == before && notifications == 1);
    CHECK(before->validateChange({"left", app, 500}) == Result::ok);
    CHECK(before->validateChange({"left", app, 501}) == Result::outOfRange);
    CHECK(before->validateChange({"left", app, false}) == Result::wrongType);
    CHECK(before->validateChange({"left", app, std::nullopt}) == Result::ok);
    CHECK(before->validateChange({"left", Level::layout, std::nullopt}) == Result::forbiddenLevel);
    CHECK(before->validateChange({"missing", app, 0}) == Result::unknownKey);
    const Change overwritten[]{{"left", app, 501}, {"left", app, 2}};
    CHECK(store.update(overwritten) == Result::outOfRange);
    CHECK(store.read() == before && notifications == 1);
    const Change invalid[]{{"right", app, std::nullopt}, {"left", app, 501}};
    CHECK(store.update(invalid) == Result::outOfRange);
    CHECK(store.read() == before && notifications == 1);
    const Change clear[]{{"left", app, std::nullopt}, {"right", app, std::nullopt}};
    CHECK(store.update(clear) == Result::ok);
    CHECK(store.update(clear) == Result::ok);
    CHECK(store.update({}) == Result::ok);
    CHECK(store.read()->version == 2 && notifications == 2);
    CHECK(store.read()->entries.at("left").overrides.empty());
    CHECK(std::get<std::int64_t>(before->entries.at("right").resolved()) == 2);

    const auto writePair = [&](int i) {
        const Change edits[]{{"left", app, i}, {"right", app, i}};
        CHECK(store.update(edits) == Result::ok);
    };
    const auto checkPair = [&] {
        const auto view = store.read();
        CHECK(std::get<std::int64_t>(view->entries.at("left").resolved()) ==
              std::get<std::int64_t>(view->entries.at("right").resolved()));
    };
#if JUBELLE_SINGLE_THREAD
    for (int i = 1; i <= 500; ++i) {
        writePair(i);
        CHECK(store.update("other", app, i) == Result::ok);
        checkPair();
    }
#else
    std::atomic<bool> ready{false};
    std::thread writer([&] {
        ready = true;
        for (int i = 1; i <= 500; ++i) writePair(i);
    });
    while (!ready.load()) std::this_thread::yield();
    for (int i = 1; i <= 500; ++i) {
        CHECK(store.update("other", app, i) == Result::ok);
        checkPair();
    }
    writer.join();
#endif
    CHECK(store.read()->version == 1002 && notifications == 1002);
    for (const auto key : {"left", "right", "other"})
        CHECK(std::get<std::int64_t>(store.read()->entries.at(key).resolved()) == 500);
}

// ARCH-R-43: writers editing different levels of one key must preserve
// each other's changes, including overrides hidden by a higher level.
void layeredWriters() {
    Store store;
    const Declaration setting{"n", Type::integer, 0, "Number", "#n",
                              {Level::profile, Level::document}};
    CHECK(store.start({&setting, 1}) == Result::ok);
    const auto write = [&](Level level, int offset) {
        for (int i = 1; i <= 256; ++i)
            CHECK(store.update("n", level, offset + i) == Result::ok);
    };
#if JUBELLE_SINGLE_THREAD
    write(Level::document, 1000);
    write(Level::profile, 0);
#else
    std::thread profile(write, Level::profile, 0);
    write(Level::document, 1000);
    profile.join();
#endif
    const auto before = store.read();
    const auto& entry = before->entries.at("n");
    CHECK(before->version == 512);
    CHECK(std::get<std::int64_t>(entry.resolved()) == 1256);
    const auto fallback = entry.inheritedAt(Level::document);
    CHECK(fallback.source == Level::profile);
    CHECK(std::get<std::int64_t>(fallback.value) == 256);
    CHECK(store.update("n", Level::document, std::nullopt) == Result::ok);
    const auto after = store.read();
    CHECK(after->version == 513);
    CHECK(after->entries.at("n").resolved() == fallback.value);
    CHECK(entry.resolveThrough().source == Level::document);
}

void schema() {
    layeredWriters();
    constexpr auto app = Level::application;
    const Declaration count{"n", Type::integer, 0, "Count", "#n",
        {app, Level::profile, Level::document, Level::layout}, 0, 1000};
    const Declaration mode{"m", Type::enumeration, Choice{"a"}, "Mode", "#m",
        {app}, {}, {}, {"a", "b"}};
    Store store;
    const auto reject = [&](Declaration d, Result expected) {
        CHECK(store.start({&d, 1}) == expected);
        CHECK(!store.read());
    };
    auto bad = count;
    bad.initial = -1;
    reject(bad, Result::outOfRange);
    bad.minimum = false;
    reject(bad, Result::wrongType);
    bad = mode;
    bad.initial = Choice{"c"};
    reject(bad, Result::invalidChoice);
    bad.choices.push_back("a");
    reject(bad, Result::invalidDeclaration);
    bad = count;
    bad.levels.clear();
    reject(bad, Result::invalidDeclaration);
    bad = count;
    bad.label = "\f\v";
    reject(bad, Result::invalidDeclaration);
    bad = count;
    bad.key = detailedLogging;
    reject(bad, Result::duplicateKey);

    const Declaration declarations[]{count, mode,
        {"r", Type::rational, Rational{}, "Ratio", "#r", {app}, {}, Rational::integer(1)},
        {"t", Type::duration, Duration{1}, "Time", "#t", {app}, Duration{0}},
        {"s", Type::string, std::string{}, "Text", "#s", {app}},
        {"p", Type::path, PathToken{"x"}, "Path", "#p", {app}}};
    CHECK(store.start(declarations) == Result::ok);
    CHECK(store.start() == Result::alreadyStarted);
    auto original = store.read();
    CHECK(store.update("?", app, 1) == Result::unknownKey);
    CHECK(store.update("p", app, std::string{}) == Result::wrongType);
    CHECK(store.update("r", app, Rational::integer(2)) == Result::outOfRange);
    CHECK(store.update("t", app, Duration{-1}) == Result::outOfRange);
    CHECK(store.update("m", app, Choice{"c"}) == Result::invalidChoice);
    CHECK(store.update("n", app, 1001) == Result::outOfRange);
    CHECK(original == store.read());
    for (auto level : {Level::layout, app, Level::document, Level::profile})
        CHECK(store.update("n", level, static_cast<int>(level) + 1) == Result::ok);
    for (auto level : {Level::layout, Level::document, Level::profile, app}) {
        CHECK(std::get<std::int64_t>(store.read()->entries.at("n").resolved()) ==
              static_cast<int>(level) + 1);
        CHECK(store.update("n", level, std::nullopt) == Result::ok);
    }
    CHECK(store.update("m", app, Choice{"b"}) == Result::ok);
    CHECK(store.update("p", app, PathToken{"folder-id"}) == Result::ok);
    CHECK(store.update("s", app, std::string{"brass"}) == Result::ok);
    CHECK(store.update("t", app, Duration{0}) == Result::ok);
    CHECK(store.update("r", app, Rational::integer(1)) == Result::ok);
    const auto retained = store.read();
    CHECK(std::get<PathToken>(retained->entries.at("p").resolved()).token == "folder-id");
    CHECK(std::get<std::string>(retained->entries.at("s").resolved()) == "brass");
    CHECK(std::get<Duration>(retained->entries.at("t").resolved()) == Duration{0});
    CHECK(std::get<Rational>(retained->entries.at("r").resolved()) == Rational::integer(1));
    const auto base = retained->version;
#if JUBELLE_SINGLE_THREAD
    for (int i = 1; i <= 1000; ++i) {
        CHECK(store.update("n", app, i) == Result::ok);
        const auto view = store.read();
        CHECK(view->version - base == static_cast<std::uint64_t>(i));
        CHECK(std::get<std::int64_t>(view->entries.at("n").resolved()) == i);
    }
#else
    std::atomic<int> ready{0};
    const auto reader = [&] {
        ++ready;
        for (;;) {
            const auto view = store.read();
            const auto n = std::get<std::int64_t>(view->entries.at("n").resolved());
            CHECK(view->version - base == static_cast<std::uint64_t>(n));
            if (n == 1000) break;
        }
    };
    std::thread first(reader), second(reader);
    while (ready.load() != 2) std::this_thread::yield();
    for (int i = 1; i <= 1000; ++i) CHECK(store.update("n", app, i) == Result::ok);
    first.join();
    second.join();
#endif
    CHECK(retained->version == base && retained->entries.at("n").overrides.empty());
    CHECK(original->version == 0 && original->entries.at("n").overrides.empty());
}
} // namespace

int main(int argc, char** argv) {
    CHECK(argc == 2);
    if (std::string_view(argv[1]) == "session") session();
    else if (std::string_view(argv[1]) == "batch") batch();
    else schema();
}
