#include <jubelle/scheduler.h>
#include <jubelle/platform/thread.h>
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <thread>

using namespace jubelle::scheduler;
using namespace std::chrono_literals;
namespace {
namespace platform = jubelle::platform;
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; std::abort(); } } while (false)
Job once(Class p = Class::background, Id doc = 1) {
    Job j;
    j.priority = p;
    j.stamp = {doc,1,{}};
    j.step = [](Context){ return Slice{true,{}}; };
    return j;
}
Handle submit(Executor& e, Job j) {
    auto s = e.submit(std::move(j));
    CHECK(s.error == Error::none);
    return s.handle;
}
void drain(Executor& e) { while (e.runSlice()) {} }

// R-T06 SPEC-002-R-34 SPEC-002-R-36 SPEC-002-R-37 SPEC-002-R-38
// SPEC-002-R-39 SPEC-002-R-44 SPEC-002-R-45 SPEC-002-R-46 SPEC-002-R-181
void ordering() {
    Options options;
    int violations = 0;
    options.contract = [&](Error err){ CHECK(err==Error::cycle); ++violations; };
    auto e = create(options);
    std::string order;
    auto queue = [&](char c, Class p, Id doc) {
        auto j = once(p,doc);
        j.on_worker = [&,c](Result){ order += c; };
        return submit(*e,std::move(j));
    };
    auto a = queue('a',Class::bulk,1);
    auto b = queue('b',Class::background,1);
    CHECK(e->depend(b,a)==Error::none);
    CHECK(e->depend(a,b)==Error::cycle);
#if JUBELLE_CHECK_LEVEL > 0
    CHECK(violations==1);
#endif
    e->change(b,Class::interactive);
    queue('c',Class::preparation,1);
    queue('d',Class::preparation,1);
    queue('e',Class::preparation,2);
    e->post([&]{order+='E';});
    drain(*e);
    CHECK(order=="abEced");
    order.clear();
    auto script = once(Class::bulk);
    script.kind = Kind::script;
    script.user_waiting = true;
    script.step = [&](Context ctx) {
        CHECK(platform::current_context()==platform::Context::W && ctx.checkpoint==1ms);
        order+='S';
        auto child = once(Class::bulk);
        child.step = [&](Context c){
            CHECK(c.checkpoint==2ms);
            order+='J';
            return Slice{true,{}};
        };
        auto results = e->join({child,child});
        CHECK(results.size()==2 && results[0].error==Error::none && results[1].error==Error::none);
        return Slice{true,{}};
    };
    queue('L',Class::background,2);
    submit(*e,std::move(script));
    drain(*e);
    CHECK(order=="SJJL");
    order.clear();
    auto yielding = once();
    yielding.step = [&,first=true](Context c) mutable {
        CHECK(c.checkpoint==1ms);
        if (first) {
            first=false;
            order+='1';
            queue('I',Class::interactive,1);
            return Slice{};
        }
        order+='2';
        return Slice{true,{}};
    };
    submit(*e,std::move(yielding));
    drain(*e);
    CHECK(order=="1I2");
    Options simulated;
    simulated.mode=Mode::deterministic;
    std::vector<Choice> delay(1001,{Event::advance,1000});
    delay.push_back({Event::commit,0});
    simulated.replay=delay;
    auto aged=create(simulated);
    order.clear();
    auto old=once(Class::bulk);
    old.on_worker=[&](Result){order+='A';};
    submit(*aged,std::move(old));
    aged->script_commit([&]{
        auto fresh=once(Class::background);
        fresh.on_worker=[&](Result){order+='B';};
        submit(*aged,std::move(fresh));
    });
    drain(*aged);
    CHECK(order=="AB" && aged->now()==1001ms);
}

// SPEC-002-R-35 SPEC-002-R-40 SPEC-002-R-41 SPEC-002-R-42 SPEC-002-R-43
void cancellation() {
    Stamp latest{1,2,5};
    Options o;
    o.current=[&](Stamp s){return s==latest;};
    auto e=create(o);
    int published=0;
    auto stale=once();
    stale.key=7;
    stale.step=[](Context){CHECK(false); return Slice{};};
    submit(*e,stale);
    auto fresh=once();
    fresh.key=7;
    fresh.stamp=latest;
    fresh.on_editor=[&](Result r){CHECK(r.stamp==latest); ++published;};
    auto running=once(Class::interactive);
    running.key=7;
    running.step=[&](Context c){
        submit(*e,fresh);
        CHECK(c.cancelled);
        return Slice{true,{}};
    };
    running.on_editor=[](Result){CHECK(false);};
    submit(*e,running);
    // A different key finishes late with an obsolete environment epoch.
    auto late=fresh;
    late.key=9;
    late.priority=Class::bulk;
    late.stamp.epoch=4;
    submit(*e,late);
    drain(*e);
    CHECK(published==1);
    auto owned=std::make_shared<int>(1);
    std::weak_ptr<int> ref=owned;
    stale.step=[owned=std::move(owned)](Context){return Slice{true,owned};};
    auto h=submit(*e,std::move(stale));
    // A moved-from std::function may keep its target (libc++ does): empty
    // the test's own copy so the check sees only what the scheduler holds.
    stale.step=nullptr;
    e->cancel(h);
    CHECK(ref.expired());
    for (auto k : {Kind::journal,Kind::save,Kind::analysis}) {
        auto j=once();
        j.kind=k;
        j.on_worker=[&](Result){ ++published; };
        submit(*e,std::move(j));
    }
    e->close(1);
    CHECK(e->submit(once()).error==Error::shutdown);
    e->shutdown();
    drain(*e);
    CHECK(published==3);
}

// SPEC-002-R-48 SPEC-002-R-186 R-T04. Synthetic immutable products,
// checkpoint order only. Memory ordering requires separate threaded tests.
Trace explore(Id seed, std::optional<std::vector<Choice>> replay={}) {
    Options o;
    o.mode=Mode::deterministic;
    o.seed=seed;
    o.build="scheduler-v1";
    o.weights={8,3,2,2,1};
    o.replay=std::move(replay);
    auto e=create(o);
    std::array<int,6> outputs{};
    auto schedule=[&](unsigned i) {
        auto j=once(Class::background,i+1);
        j.key=1;
        j.step=[i,n=0](Context) mutable {
            if (++n<3) return Slice{};
            return Slice{true,std::make_shared<const unsigned>(i*i+1)};
        };
        j.on_editor=[&,i](Result r){
            outputs[i]=static_cast<int>(*std::static_pointer_cast<const unsigned>(r.value));
        };
        submit(*e,std::move(j));
    };
    for (unsigned i=0;i<6;++i) schedule(i);
    e->script_commit([&]{schedule(0);});
    drain(*e);
    for (unsigned i=0;i<6;++i)
        while (!outputs[i]) { schedule(i); drain(*e); }
    auto trace=e->trace();
    if (outputs!=std::array<int,6>{1,2,5,10,17,26}) {
        std::cerr<<trace.build<<" seed "<<seed;
        for (auto c:trace.choices) std::cerr<<" "<<static_cast<int>(c.event)<<"/"<<c.target;
        CHECK(false);
    }
    return trace;
}

// SPEC-002-R-41 SPEC-002-R-43 SPEC-002-R-129. Retaining completed
// handles must not keep the cancelled job's captures alive.
void full_queue() {
    auto e=create();
    auto resource=std::make_shared<int>(42);
    std::weak_ptr<int> released=resource;
    std::vector<Handle> handles;
    for (int i=0;i<10000;++i) {
        auto j=once();
        j.step=[resource](Context){ CHECK(false); return Slice{true,resource}; };
        handles.push_back(submit(*e,std::move(j)));
    }
    resource.reset();
    CHECK(!released.expired());
    CHECK(e->submit(once()).error==Error::busy);
    int completed=0;
    auto other=once(Class::background,2);
    other.on_worker=[&](Result){ ++completed; };
    submit(*e,std::move(other));
    e->close(1);
    CHECK(released.expired());
    CHECK(e->submit(once()).error==Error::shutdown);
    drain(*e);
    CHECK(completed==1);
}

// SPEC-002-R-186 Shrinking away the commit invalidates the subsequent
// run choice. Replay skips it and completes with legal fallback events.
void shortened_trace() {
    Options options;
    options.mode=Mode::deterministic;
    std::vector<Choice> choices{{Event::commit,0},{Event::run,2},{Event::editor,0}};
    choices.erase(choices.begin());
    choices.push_back({static_cast<Event>(99),0});
    options.replay=choices;
    auto e=create(options);
    int completed=0;
    auto j=once();
    j.on_editor=[&](Result){ ++completed; };
    submit(*e,j);
    e->script_commit([&]{submit(*e,j);});
    drain(*e);
    auto trace=e->trace();
    CHECK(completed==2 && trace.choices.size()==5);
    CHECK(trace.choices.front().event==Event::run && trace.choices.front().target==1);
    auto shortened=explore(17).choices;
    shortened.erase(shortened.begin(),shortened.begin()+3);
    auto replay=explore(0,shortened);
    CHECK(explore(1,replay.choices).choices==replay.choices);
}

// SPEC-002-R-47 SPEC-002-R-48 R-T06 R-T18
void pool() {
    Options o;
    o.mode=Mode::pool;
    o.processors=4;
    auto e=create(o);
    CHECK(e->workers()==(platform::threads_available()?3u:1u));
    std::atomic_int done=0;
    for (int i=0;i<500;++i) {
        auto j=once(Class::bulk,static_cast<Id>(i%20+1));
        j.step=[&,n=0](Context) mutable {
            if (++n==3) { ++done; return Slice{true,{}}; }
            return Slice{};
        };
        submit(*e,std::move(j));
        if (i==100) e->configure(Profile::low,false);
        if (i==250) e->configure(Profile::balanced,false);
        if (i==400) e->configure(Profile::automatic,true);
    }
    auto deadline=e->now()+10s;
    while (done!=500 && e->now()<deadline) e->runSlice();
    CHECK(done==500);
    e->shutdown();
    CHECK(e->submit(once()).error==Error::shutdown);
}
} // namespace
int main() {
    full_queue();
    shortened_trace();
    ordering();
    cancellation();
    for (Id i=0;i<1000;++i) {
        auto t=explore(i);
        CHECK(explore(i).choices==t.choices);
        CHECK(explore(0,t.choices).choices==t.choices);
    }
    pool();
    std::cout<<"scheduler passed, 1000 seeds with repeat and replay\n";
}
