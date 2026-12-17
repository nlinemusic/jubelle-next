#include "jubelle/settings/settings.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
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

void schema() {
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
    else schema();
}
