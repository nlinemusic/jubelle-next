#include <jubelle/runtime/log.h>
#include <jubelle/platform/thread.h>
#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <mutex>

namespace jubelle::runtime {
namespace {
using namespace std::literals;
using U = std::uint64_t;
using Time = std::int64_t;
constexpr Time second = 1000000000;
using platform::Context;
static_assert(std::atomic<U>::is_always_lock_free);

struct Event {
    Key key{};
    Time mono{}, utc{};
    Context context{};
    U value{}, thread{}, epoch{}, lost{}, order{};
    Root root{};
    std::string_view extension{};
    Key original{Key::count};
    bool file{};
};
struct Pulse { Key key; U epoch, frames; };

// Only numbers and fixed, JSON-safe registry strings reach the encoder.
// No formatting library, locale, caller text or heap use even for Fatal.
struct Line {
    std::array<char,512> data;
    unsigned used{};
    void add(std::string_view s) noexcept {
        if (s.size()>data.size()-used) std::terminate();
        std::copy(s.begin(),s.end(),data.begin()+used);
        used+=static_cast<unsigned>(s.size());
    }
    template<std::integral T> void add(T n) noexcept {
        auto result=std::to_chars(data.begin()+used,data.end(),n);
        if (result.ec!=std::errc{}) std::terminate();
        used=static_cast<unsigned>(result.ptr-data.begin());
    }
    std::string_view render(const Event& e) noexcept {
        used=0;
        auto& m=registry[index(e.key)];
        constexpr const char* levels[]{"Fatal","Error","Warning","Info","Debug","Trace"};
        constexpr const char* contexts[]{"none","E","W","IO","RT","F","LOG"};
        constexpr const char* roots[]{"app-data","projects","documents","temp","install","other"};
        constexpr const char* kinds[]{"title","name","path","text","user","audio","midi","third-party","plugin"};
        auto c=static_cast<unsigned>(e.context);
        auto context=contexts[c<std::size(contexts)?c:0];
        add(R"({"mono_ns":)"); add(e.mono);
        add(R"(,"utc_ms":)"); add(e.utc);
        add(R"(,"level":")"); add(levels[static_cast<unsigned>(m.level)]);
        add(R"(","context":")"); add(context);
        add(R"(","thread":"jn-)"); add(context); add(e.thread);
        add(R"(","module":")"); add(m.module);
        add(R"(","key":")"); add(m.key);
        add(R"(","params":{")"); add(m.parameter); add(R"(":)");
        switch (m.type) {
        case Type::number: add(e.value); break;
        case Type::sensitive:
            add(R"("‹redacted:)"); add(kinds[e.value<std::size(kinds)?e.value:3]); add(R"(›")");
            break;
        case Type::path: {
            auto r=static_cast<unsigned>(e.root);
            add(R"("<)"); add(roots[r<std::size(roots)?r:5]);
            add(">/…/<file#"); add(e.value); add(">"); add(e.extension); add("\"");
            break;
        }
        }
        add("}");
        if (e.key==Key::dropout) {
            add(R"(,"epoch":)"); add(e.epoch);
        }
        if (e.lost) { add(R"(,"rt_dropped":)"); add(e.lost); }
        if (e.original!=Key::count) {
            add(R"(,"original":")"); add(registry[index(e.original)].key); add("\"");
        }
        add("}\n");
        return {data.data(),used};
    }
};

// A slot's state publishes its eviction priority. Only the successful
// claimant touches the payload until releasing it to readers or writers.
enum class Status { busy, empty, verbose, info, protectedLevel };
struct Slot {
    std::atomic<Status> state{Status::empty};
    Event event;
    bool claim(Status expected) noexcept {
        return state.compare_exchange_strong(expected,Status::busy,std::memory_order_acquire);
    }
};
struct Window { Time secondId{-1}; U count{}, lost{}; bool file{}; };
}

struct Logger::State {
    platform::Clock& clock;
    LogFiles& files;
    std::array<Slot,capacity> queue{};
    std::atomic<U> ticket{};
    std::atomic<U> drops{};
    std::array<Pulse,rtCapacity> audio{};
    std::atomic<unsigned> head{},tail{};
    std::atomic<U> lost{};
    std::atomic<bool> debug{}, stop{};
    platform::Thread worker;
    std::mutex writer;
    std::array<Line,5000> lines{};
    U written{};
    std::array<Window,index(Key::count)> windows{};
    bool online{}, gap{};
    Time failed{}, retry{}, flushed{};
    std::size_t bytes{};
#if JUBELLE_DEV_LOG
    std::atomic<bool> console{};
#endif
    State(platform::Clock& c,LogFiles& f) : clock(c), files(f) {}

    Event event(Key k,U v,Context c) const noexcept {
        Event e{};
        e.key=k;
        e.value=v;
        e.context=c;
        e.mono=clock.monotonic_ns();
        e.utc=clock.wall_clock_utc_ns()/1000000;
        auto level=registry[index(k)].level;
        e.file=level<=Level::Info || (level==Level::Debug && debug.load());
        return e;
    }
    void push(const Event& e) noexcept {
        auto level=registry[index(e.key)].level;
        auto priority=level<=Level::Warning ? Status::protectedLevel :
                      level==Level::Info ? Status::info : Status::verbose;
        auto first=ticket.fetch_add(1,std::memory_order_relaxed);
        for (auto candidate : {Status::empty,Status::verbose,Status::info}) {
            if (candidate>=priority) break;
            for (unsigned i=0; i<capacity; ++i) {
                auto& slot=queue[(first+i)%capacity];
                if (slot.state.load(std::memory_order_relaxed)!=candidate || !slot.claim(candidate))
                    continue;
                if (candidate!=Status::empty) ++drops;
                slot.event=e;
                slot.event.order=first;
                slot.state.store(priority,std::memory_order_release);
                return;
            }
        }
        ++drops;
    }
    void fail(Time now) noexcept {
        files.close();
        if (!gap) failed=now;
        gap=true;
        online=false;
        retry=now+30*second;
    }
    void flush(Time now) noexcept {
        if (!files.flush()) fail(now);
        else flushed=now;
    }
    void connect(Time now) noexcept {
        if (online || now<retry) return;
        if (!files.open(clock.wall_clock_utc_ns()/1000000)) { fail(now); return; }
        online=true;
        bytes=0;
        flushed=now;
        if (gap) {
            emit(event(Key::gap,static_cast<U>((now-failed)/1000000),Context::LOG));
            if (online) flush(now);
            gap=!online;
        }
    }
    void emit(const Event& e) noexcept {
        auto line=lines[written++%lines.size()].render(e);
#if JUBELLE_DEV_LOG
        if (console.load()) std::fwrite(line.data(),1,line.size(),stderr);
#endif
        if (!e.file || !online) return;
        auto now=clock.monotonic_ns();
        // [confirm] SPEC-002-R-107: decimal MB, never split a line.
        if (bytes+line.size()>5000000-512 && e.key!=Key::fatal) {
            flush(now);
            if (!online) return;
            files.close();
            online=false;
            connect(now);
            if (!online) return;
        }
        if (bytes+line.size()>5000000 || !files.append(line)) { fail(now); return; }
        bytes+=line.size();
        if (registry[index(e.key)].level<=Level::Error) flush(now);
    }
    void finish(Key k) noexcept {
        auto& w=windows[index(k)];
        if (w.count>20) {
            auto e=event(Key::repeated,w.count-20,Context::LOG);
            e.original=k;
            e.lost=w.lost;
            e.file=w.file;
            emit(e);
        }
        w={};
    }
    void accept(Event e) noexcept {
        auto& w=windows[index(e.key)];
        // [confirm] SPEC-002-R-111: aligned monotonic seconds, with late
        // arrivals charged to the most recent open window for that key.
        auto bucket=e.mono/second;
        if (bucket>w.secondId) { finish(e.key); w.secondId=bucket; }
        w.file=e.file;
        if (++w.count<=20) emit(e);
        else w.lost+=e.lost;
    }
    void pump(bool final=false) noexcept {
        std::lock_guard guard(writer);
        connect(clock.monotonic_ns());
        std::array<Event,capacity> batch{};
        unsigned n=0;
        for (auto& slot : queue) {
            auto state=slot.state.load(std::memory_order_relaxed);
            if (state<=Status::empty || !slot.claim(state)) continue;
            auto e=slot.event;
            slot.state.store(Status::empty,std::memory_order_release);
            batch[n++]=e;
        }
        // Restore timestamp order after wrap-around and priority evictions.
        std::sort(batch.begin(),batch.begin()+n,[](const Event& a,const Event& b) {
            return a.mono==b.mono ? a.order<b.order : a.mono<b.mono;
        });
        for (unsigned i=0;i<n;++i) accept(batch[i]);
        auto end=head.load(std::memory_order_acquire);
        auto pos=tail.load(std::memory_order_relaxed);
        while (pos!=end) {
            auto pulse=audio[pos++%rtCapacity];
            tail.store(pos,std::memory_order_release);
            auto e=event(pulse.key,pulse.frames,Context::RT);
            e.epoch=pulse.epoch;
            e.lost=lost.exchange(0);
            accept(e);
        }
        auto now=clock.monotonic_ns();
        for (std::size_t i=0;i<windows.size();++i)
            if (final || windows[i].secondId<now/second) finish(static_cast<Key>(i));
        if (online && (final || now-flushed>=second)) flush(now);
        if (final) files.close();
    }
};

Logger::Logger(State* s) noexcept : s_(s) {}
std::unique_ptr<Logger> Logger::create(platform::Clock& c,LogFiles& f) noexcept try {
    return std::unique_ptr<Logger>(new Logger(new State(c,f)));
} catch (...) { return {}; }

bool Logger::start() noexcept try {
    if (!platform::threads_available() || s_->worker.joinable()) return false;
    auto result=platform::Thread::start({"jn-LOG0",Context::LOG,platform::ThreadPriority::utility},
        [this] {
            while (!s_->stop.load()) {
                drain();
                std::this_thread::sleep_for(5ms);
            }
            s_->pump(true);
        });
    if (!result) return false;
    s_->worker=std::move(result).value();
    return true;
} catch (...) { return false; }
Logger::~Logger() {
    s_->stop=true;
    if (s_->worker.joinable()) s_->worker.join();
    else s_->pump(true);
}
void Logger::drain() noexcept { s_->pump(); }
void Logger::detailed(bool enabled) noexcept { s_->debug=enabled; }
U Logger::dropped() const noexcept { return s_->drops.load(); }
#if JUBELLE_DEV_LOG
void Logger::console(bool enabled) noexcept { s_->console=enabled; }
#endif
void Logger::submit(Key k,U v,const PathToken* path) noexcept {
    auto context=platform::current_context();
    if (context==Context::RT) { ++s_->drops; return; }
    auto e=s_->event(k,v,context);
    // [confirm] SPEC-002-R-101: platform names allocate and can include
    // user text. Assign a stable, process-local numeric thread alias.
    static std::atomic<U> sequence{};
    thread_local const U alias=++sequence;
    e.thread=alias;
    if (path) { e.root=path->root(); e.extension=path->extension(); }
    if (k==Key::fatal) {
        // [confirm] SPEC-002-R-110: unusable if LOG itself failed while
        // holding writer. Never deadlock or reopen files in the crash path.
        std::unique_lock guard(s_->writer,std::try_to_lock);
        if (guard) s_->emit(e);
        else ++s_->drops;
    } else s_->push(e);
}
void Logger::rtDropout(U epoch,U frames) noexcept {
    auto h=s_->head.load(std::memory_order_relaxed);
    if (h-s_->tail.load(std::memory_order_acquire)==rtCapacity) {
        s_->lost.fetch_add(1,std::memory_order_relaxed);
        return;
    }
    s_->audio[h%rtCapacity]={Key::dropout,epoch,frames};
    s_->head.store(h+1,std::memory_order_release);
}
std::vector<std::string> Logger::recent(unsigned limit) const noexcept try {
    std::lock_guard guard(s_->writer);
    std::vector<std::string> out;
    auto n=std::min<U>({limit,s_->written,s_->lines.size()});
    for (U i=s_->written-n; i<s_->written; ++i) {
        auto& line=s_->lines[i%s_->lines.size()];
        out.emplace_back(line.data.data(),line.used);
    }
    return out;
} catch (...) { return {}; }
} // namespace jubelle::runtime
