// B-RT-CANCEL / B-RT-SCHED SPEC-002-R-163 SPEC-002-R-164
// Invoke on reference hardware in Release. Exit nonzero on budget miss.
#include <jubelle/scheduler.h>
#include <algorithm>
#include <iostream>
#include <thread>
using namespace jubelle::scheduler;
using namespace std::chrono_literals;
namespace {
using Clock = std::chrono::steady_clock;
using Samples = std::vector<double>;
double elapsed(Clock::time_point t) {
    return std::chrono::duration<double,std::micro>(Clock::now()-t).count();
}
bool report(const char* label, Samples& samples, double limit, double median=0) {
    std::sort(samples.begin(),samples.end());
    auto p50=samples[samples.size()/2], p99=samples[samples.size()*99/100];
    std::cout<<label<<" us median "<<p50<<" p99 "<<p99<<"\n";
    return p99<=limit && (median == 0.0 || p50<=median);
}
}
int main() {
    Options o;
    o.mode=Mode::pool;
    o.processors=3;
    auto e=create(o);
    if (e->workers()!=2) return 2;
    Job load;
    load.priority=Class::housekeeping;
    load.step=[](Context){
        auto t=Clock::now();
        while (Clock::now()-t<100us) {}
        return Slice{};
    };
    for (int i=0;i<2;++i) if (!e->submit(load).handle) return 2;
    bool pass=true;
    Samples submissions;
    for (auto p : {Class::interactive,Class::preparation,Class::background,Class::bulk,Class::housekeeping}) {
        Samples starts,cancels;
        for (int i=0;i<500;++i) {
            std::atomic<double> start{-1};
            Job j;
            j.priority=p;
            j.stamp.document=2;
            auto handle=std::make_shared<int>();
            std::weak_ptr<int> sentinel=handle;
            Clock::time_point t;
            j.step=[&,resource=std::move(handle)](Context c){
                (void)resource;
                if (start<0) start=elapsed(t);
                auto begin=Clock::now();
                while (!c.cancelled && Clock::now()-begin<100us) {}
                return Slice{};
            };
            t=Clock::now();
            auto s=e->submit(std::move(j));
            submissions.push_back(elapsed(t));
            if (!s.handle) return 2;
            while (start<0) std::this_thread::yield();
            starts.push_back(start.load());
            auto cancelled=Clock::now();
            e->cancel(s.handle);
            while (!sentinel.expired()) std::this_thread::yield();
            cancels.push_back(elapsed(cancelled));
        }
        if (p==Class::interactive) pass=report("Interactive",starts,1000)&&pass;
        if (p==Class::preparation) pass=report("Preparation",starts,5000)&&pass;
        std::cout<<"class "<<static_cast<int>(p)<<" ";
        pass=report("cancel",cancels,p<=Class::preparation?3000:2000)&&pass;
    }
    return report("submit",submissions,10,2) && pass ? 0 : 1;
}
