#include <jubelle/runtime/log.h>
#include <jubelle/platform/thread.h>
#include <catch2/catch_test_macros.hpp>
#include <atomic>
#include <fstream>

namespace {
using namespace jubelle::runtime;
using U=std::uint64_t;
namespace fs=std::filesystem;
namespace platform=jubelle::platform;
constexpr std::int64_t sec=1000000000;
struct Sink : LogFiles {
    int opens{}, flushes{};
    std::size_t size{}, largest{};
    bool broken{};
    std::string text;
    bool open(std::int64_t) noexcept override { ++opens; size=0; return !broken; }
    bool append(std::string_view s) noexcept override {
        if (broken) return false;
        size+=s.size();
        largest=std::max(largest,size);
        text+=s;
        return true;
    }
    bool flush() noexcept override { ++flushes; return !broken; }
    void close() noexcept override {}
};
struct Fixture {
    platform::ManualClock clock;
    Sink sink;
    std::unique_ptr<Logger> log=Logger::create(clock,sink);
};
TEST_CASE("SPEC-002-R-99 SPEC-002-R-100 SPEC-002-R-101 SPEC-002-R-114 defaults and switch") {
    Fixture f;
    f.clock.advance(1234567);
    f.log->write<Key::details>(Sensitive(SensitiveKind::user,"x"));
    f.log->drain();
    REQUIRE(f.sink.text.empty());
    REQUIRE(f.log->recent().front().find("\"utc_ms\":1")!=std::string::npos);
    f.log->detailed(true);
    f.log->write<Key::details>(Sensitive(SensitiveKind::user,"x"));
    f.log->drain();
    REQUIRE(f.sink.text.find("Debug")!=std::string::npos);
#if JUBELLE_DEV_LOG
    f.log->console(false);
    f.log->write<Key::trace>(U{7});
    f.log->drain();
    REQUIRE(f.log->recent().back().find("Trace")!=std::string::npos);
#endif
    f.log.reset();
    f.sink.text.clear();
    f.log=Logger::create(f.clock,f.sink);
    f.log->write<Key::details>(Sensitive(SensitiveKind::user,"x"));
    f.log->drain();
    REQUIRE(f.sink.text.empty());
}

TEST_CASE("SPEC-002-R-102 SPEC-002-R-103 SPEC-002-R-104 SPEC-002-R-105 SPEC-002-R-108 R-T13 R-T16 privacy") {
    static_assert(!Argument<Key::revision,Sensitive> && !Argument<Key::revision,const char*>);
    static_assert(!Argument<Key::opened,fs::path> && !Argument<Key::details,std::string>);
    static_assert(!Argument<Key::library,std::string_view> && !Argument<Key::plugin,const char*>);
    Fixture f;
    f.log->detailed(true);
    Paths paths;
    auto token=paths.token(Root::projects,"Canary42/Canary42.mid");
    REQUIRE(token.id()==paths.token(Root::projects,"Canary42/Canary42.mid").id());
    f.log->write<Key::opened>(token);
    f.log->write<Key::opened>(paths.token(Root::other,"secret.Canary42"));
    for (auto kind : {SensitiveKind::title,SensitiveKind::name,SensitiveKind::text,
                      SensitiveKind::user,SensitiveKind::path,SensitiveKind::audio,
                      SensitiveKind::midi,SensitiveKind::thirdParty,SensitiveKind::plugin}) {
        Sensitive value(kind,"Canary42 é é \n \"");
        f.log->write<Key::details>(value);
        f.log->write<Key::library>(value);
        f.log->write<Key::plugin>(value);
    }
    f.log->drain();
    REQUIRE(f.sink.text.find("<projects>/…/<file#1>.mid")!=std::string::npos);
    REQUIRE(f.sink.text.find("‹redacted:midi›")!=std::string::npos);
    REQUIRE(f.sink.text.find("Canary42")==std::string::npos);
    REQUIRE(f.sink.text.find("secret")==std::string::npos);
    for (auto& line : f.log->recent()) {
        REQUIRE(line.find("Canary42")==std::string::npos);
        REQUIRE(line.ends_with("}\n"));
        REQUIRE(line.find('\n')==line.size()-1);
    }
}

TEST_CASE("SPEC-002-R-106 SPEC-002-R-107 R-T14 rolling limits and flush") {
    Fixture f;
    for (U n=0;n<40000;++n) {
        f.log->write<Key::revision>(n);
        if (n%20==19) { f.log->drain(); f.clock.advance(sec); }
    }
    REQUIRE(f.sink.opens==2);
    REQUIRE(f.sink.largest<=5000000);
    REQUIRE(f.sink.flushes>=1999);
    REQUIRE(f.log->recent().size()==200);
    auto lines=f.log->recent(6000);
    REQUIRE(lines.size()==5000);
    REQUIRE(lines.front().find("\"revision\":35000")!=std::string::npos);
    auto count=f.sink.flushes;
    f.log->write<Key::failure>(U{1});
    f.log->drain();
    REQUIRE(f.sink.flushes>count);
    count=f.sink.flushes;
    f.log->write<Key::fatal>(U{2});
    REQUIRE(f.sink.flushes==count+1);
    REQUIRE(f.sink.text.find("Fatal")!=std::string::npos);
}

TEST_CASE("SPEC-002-R-107 private local storage retention") {
    auto root=fs::canonical(fs::temp_directory_path())/
        ("jn-runtime-"+std::to_string(platform::monotonic_ns()));
    REQUIRE(fs::create_directory(root));
    struct Cleanup {
        fs::path root;
        ~Cleanup() { std::error_code ec; fs::remove_all(root,ec); }
    } cleanup{root};
    auto files=localFiles(root);
    REQUIRE(files->open(0));
    files->close();
    for (int i=0;i<12;++i) {
        auto file=localFiles(root);
        REQUIRE(file->open(15LL*86400000+i));
        REQUIRE(file->append("{}\n"));
        REQUIRE(file->flush());
    }
    unsigned count=0;
    for (auto& entry : fs::directory_iterator(root/"Logs")) {
        REQUIRE(entry.file_size()==3);
        ++count;
    }
    REQUIRE(count==10);
#ifndef _WIN32
    auto mask=fs::perms::group_all|fs::perms::others_all;
    REQUIRE((fs::status(root/"Logs").permissions()&mask)==fs::perms::none);
#endif
}

TEST_CASE("SPEC-002-R-109 SPEC-002-R-111 drop count and per-key windows") {
    Fixture f;
    for (U i=0;i<Logger::rtCapacity+3;++i) f.log->rtDropout(i,128);
    f.log->drain();
    REQUIRE(f.log->recent().size()==20);
    REQUIRE(f.sink.text.find("\"rt_dropped\":3")!=std::string::npos);
    f.clock.advance(sec);
    f.log->drain();
    REQUIRE(f.log->recent().size()==21);
    REQUIRE(f.sink.text.find("\"count\":1004")!=std::string::npos);
    f.log->rtDropout(12345,16);
    f.log->drain();
    REQUIRE(f.sink.text.find("\"epoch\":12345")!=std::string::npos);
}

TEST_CASE("SPEC-002-R-110 priority eviction and protected saturation") {
    Fixture f;
    f.log->write<Key::details>(Sensitive(SensitiveKind::title,"x"));
    for (U i=1;i<Logger::capacity;++i) f.log->write<Key::revision>(i);
    f.log->write<Key::stall>(U{1});
    f.log->drain();
    for (auto& line : f.log->recent()) REQUIRE(line.find("Debug")==std::string::npos);
    REQUIRE(f.log->dropped()==1);
    for (U i=0;i<Logger::capacity;++i) f.log->write<Key::stall>(i);
    f.log->write<Key::failure>(U{2});
    f.log->write<Key::revision>(U{3});
    REQUIRE(f.log->dropped()==3);
    f.log->drain();
    REQUIRE(f.sink.text.find("Error")==std::string::npos);
}

TEST_CASE("SPEC-002-R-110 concurrent bounded producers and drain") {
    platform::SystemClock clock;
    Sink sink;
    auto log=Logger::create(clock,sink);
    auto produce=[&] { for (U i=0;i<5000;++i) log->write<Key::revision>(i); };
    if (platform::threads_available()) {
        REQUIRE(log->start());
        std::array<std::thread,8> threads;
        for (auto& t:threads) t=std::thread(produce);
        std::thread audio([&] { for (U i=0;i<10000;++i) log->rtDropout(i,64); });
        for (auto& t:threads) t.join();
        audio.join();
    } else {
        REQUIRE(!log->start());
        for (int i=0;i<8;++i) { produce(); log->drain(); }
    }
    REQUIRE(log->dropped()<40000);
    log.reset();
    REQUIRE(sink.text.find("revision")!=std::string::npos);
    REQUIRE(sink.flushes>=1);
}

TEST_CASE("SPEC-002-R-112 disk fault keeps ring and retries every 30 seconds") {
    Fixture f;
    f.log->drain();
    f.sink.broken=true;
    f.log->write<Key::failure>(U{123});
    f.log->drain();
    REQUIRE(f.log->recent().size()==1);
    f.clock.advance(29*sec);
    f.log->drain();
    REQUIRE(f.sink.opens==1);
    f.clock.advance(sec);
    f.log->drain();
    REQUIRE(f.sink.opens==2);
    f.sink.broken=false;
    f.clock.advance(30*sec);
    f.log->drain();
    REQUIRE(f.sink.opens==3);
    REQUIRE(f.sink.text.find("\"ms\":60000")!=std::string::npos);
}

TEST_CASE("SPEC-002-R-107 numeric rotation order and 14 day boundary") {
    auto root=fs::canonical(fs::temp_directory_path())/
        ("jn-age-"+std::to_string(platform::monotonic_ns()));
    REQUIRE(fs::create_directory(root));
    struct Cleanup {
        fs::path root;
        ~Cleanup() { std::error_code ec; fs::remove_all(root,ec); }
    } cleanup{root};
    auto dir=root/"Logs";
    auto files=localFiles(root);
    for (unsigned i=0;i<14;++i) {
        REQUIRE(files->open(0));
        files->close();
    }
    std::array<bool,14> kept{};
    for (auto& entry:fs::directory_iterator(dir)) {
        auto name=entry.path().stem().string();
        kept.at(std::stoul(name.substr(name.rfind('-')+1)))=true;
    }
    for (unsigned i=0;i<14;++i) REQUIRE(kept[i]==(i>=4));
    files=localFiles(root);
    constexpr auto fortnight=14LL*86400000;
    REQUIRE(files->open(fortnight));
    files->close();
    REQUIRE(std::distance(fs::directory_iterator(dir),fs::directory_iterator())==10);
    REQUIRE(files->open(fortnight+1));
    files->close();
    REQUIRE(std::distance(fs::directory_iterator(dir),fs::directory_iterator())==2);
#ifndef _WIN32
    platform::ManualClock clock;
    clock.advance(fortnight*1000000);
    auto log=Logger::create(clock,*files);
    log->drain();
    fs::remove_all(dir);
    clock.advance(sec);
    log->drain();
    clock.advance(30*sec);
    log->drain();
    REQUIRE(fs::exists(dir));
    REQUIRE(log->recent().back().find("\"gap\"")!=std::string::npos);
#endif
}

TEST_CASE("SPEC-002-R-110 fatal published synchronously inside blocked writer") {
    struct Reentrant : Sink {
        Logger* logger{};
        bool observed{};
        bool append(std::string_view textLine) noexcept override {
            if (!observed) {
                logger->write<Key::fatal>(U{1234});
                observed=logger->fatalRecord().find("\"code\":1234")!=std::string::npos;
            }
            return Sink::append(textLine);
        }
    } sink;
    platform::ManualClock clock;
    auto log=Logger::create(clock,sink);
    sink.logger=log.get();
    REQUIRE(log->fatalRecord().empty());
    log->write<Key::revision>(U{1});
    log->drain();
    log->drain();
    REQUIRE(sink.observed);
    REQUIRE(log->recent().size()==2);
    REQUIRE(log->dropped()==0);
    REQUIRE(sink.flushes==1);
    REQUIRE(sink.text.ends_with(log->fatalRecord()));
}

TEST_CASE("SPEC-002-R-110 SPEC-002-R-112 producers during a failing write and recovery") {
    struct Paused : Sink {
        std::atomic<bool> entered{}, resume{};
        bool append(std::string_view s) noexcept override {
            if (!entered.exchange(true)) {
                entered.notify_one();
                resume.wait(false);
                return false;
            }
            return Sink::append(s);
        }
    } sink;
    platform::ManualClock clock;
    auto log=Logger::create(clock,sink);
    log->write<Key::revision>(U{2});
    auto fill=[&] {
        for (U i=0;i<Logger::capacity;++i) log->write<Key::revision>(i);
        log->write<Key::failure>(U{51});
    };
    if (platform::threads_available()) {
        std::thread writer([&] { log->drain(); });
        sink.entered.wait(false);
        fill();
        log->write<Key::fatal>(U{111});
        auto saved=log->fatalRecord();
        sink.resume=true;
        sink.resume.notify_one();
        writer.join();
        REQUIRE(saved.find("\"code\":111")!=std::string_view::npos);
    } else {
        sink.resume=true;
        log->drain();
        fill();
    }
    REQUIRE(log->dropped()==1);
    log->drain();
    bool found=false;
    for (auto& line:log->recent()) if (line.find("\"code\":51")!=std::string::npos) found=true;
    REQUIRE(found);
    clock.advance(30*sec);
    log->write<Key::failure>(U{52});
    log->drain();
    REQUIRE(sink.opens==2);
    REQUIRE(sink.text.find("\"gap\"")<sink.text.find("\"code\":52"));
    REQUIRE(sink.text.find("\"code\":52")!=std::string::npos);
}
} // namespace

TEST_CASE("SPEC-002-R-107 retention leaves noncanonical numeric filenames alone") {
    auto root=fs::canonical(fs::temp_directory_path())/
        ("jn-retain-"+std::to_string(platform::monotonic_ns()));
    REQUIRE(fs::create_directory(root));
    struct Cleanup {
        fs::path root;
        ~Cleanup() { std::error_code ec; fs::remove_all(root,ec); }
    } cleanup{root};
    auto files=localFiles(root);
    REQUIRE(files->open(0));
    files->close();
    const auto dir=root/"Logs";
    const char* other[]{"0001-2-3.jsonl","1-02-3.jsonl","1-2-03.jsonl",
                        "-0-2-3.jsonl","1-0-3.jsonl","1-2-4294967296.jsonl"};
    for (auto name:other) REQUIRE(static_cast<bool>(std::ofstream(dir/name)<<"keep"));
    REQUIRE(files->open(15LL*86400000));
    files->close();
    for (auto name:other) REQUIRE(fs::file_size(dir/name)==4);
}
