#pragma once
#include "boundary.h"
#include "mix.h"

namespace jubelle::mix {
using Frame = std::int64_t;
struct Stamp { Frame frame; unsigned token; };
enum class Action { play, stop, lost, pause, resume };
struct Request {
    Action action;
    std::uint64_t serial;
    Frame start{}, end{};
    bool loop{};
};
struct Report {
    Frame head{};
    std::uint64_t serial{}, calls{}, underruns{}, late{}, dropped{};
    double meanLoad{}, maxLoad{};
    bool running{}, lost{}, paused{};
    unsigned buffered{}; // rendered but not yet delivered to the device
};

// One producer, one callback thread. Owner pins the timeline and source
// until stream teardown. All searches take place on the producer side.
template<std::size_t Capacity>
class Quantum {
    struct Command { Request request; std::size_t first; };
    audio::Ring<Command,Capacity> requests;
    audio::Ring<Report,Capacity> reports;
    std::span<const Stamp> events;
    Command current{}, pending{};
    bool changed{}, hold{};
    Report state{};
    std::size_t next{};
    std::array<Pair,64> block{};
    std::uint64_t controlSerial{};
    unsigned read{}, filled{}, rate{};

    // Snapshot commands once per callback. Keep them pending through
    // short reads, and never let a later play conceal a device loss.
    void receive() noexcept {
        Command cmd{};
        for (std::size_t n=0; n<Capacity && requests.pop(cmd); ++n) {
            if (state.lost || (changed && pending.request.action==Action::lost)) continue;
            if (cmd.request.action==Action::pause || cmd.request.action==Action::resume) {
                if (changed && pending.request.action==Action::stop) continue;
                hold=cmd.request.action==Action::pause;
                controlSerial=cmd.request.serial;
                continue;
            }
            hold=false;
            controlSerial=cmd.request.serial;
            pending = cmd;
            changed = true;
        }
    }

    template<class Source>
    void render(Source& source) noexcept {
        if (changed) current = pending;
        const auto& req = current.request;
        if (changed) {
            changed = false;
            state.lost = req.action==Action::lost;
            state.serial = controlSerial;
            state.running = req.action==Action::play;
            state.paused=false;
            if (state.running) {
                state.head = req.start;
                next = current.first;
                source.start(state.head);
            } else source.release();
        }
        read = filled = 0;
        while (filled < block.size()) {
            if (state.running) {
                while (next<events.size() && events[next].frame==state.head)
                    source.event(events[next++].token);
            }
            block[filled++] = state.lost ? Pair{} : source.sample();
            if (state.running && ++state.head == req.end) {
                source.release();
                if (req.loop) {
                    state.head = req.start;
                    next = current.first;
                    source.start(state.head);
                } else state.running = false;
                break;
            }
        }
    }

public:
    bool prepare(unsigned hz, std::span<const Stamp> timeline) noexcept {
        if (rate || hz<8000 || hz>384000) return false;
        for (std::size_t i=1; i<timeline.size(); ++i)
            if (timeline[i].frame < timeline[i-1].frame) return false;
        rate = hz;
        events = timeline;
        return true;
    }
    bool send(Request request) noexcept {
        if (!rate) return false;
        std::size_t first = 0;
        if (request.action==Action::play) {
            if (request.start>=request.end) return false;
            if (!events.empty()) {
                const auto it = std::lower_bound(events.begin(),events.end(),request.start,
                    [](Stamp s, Frame f){ return s.frame<f; });
                first = static_cast<std::size_t>(it-events.begin());
            }
        }
        return requests.push({request,first});
    }
    bool poll(Report& report) noexcept { return reports.pop(report); }

    template<class Source>
    void process(std::span<Pair> buffer, Source& source, bool underrun,
                 audio::Tick (*clockNs)() noexcept) noexcept {
        static_assert(noexcept(source.sample()) && noexcept(source.start(Frame{}))
                      && noexcept(source.event(0u)) && noexcept(source.release()));
        audio::AudioScope scope;
        if (!rate || buffer.empty()) {
            std::fill(buffer.begin(),buffer.end(),Pair{});
            return;
        }
        const auto begin = clockNs();
        const auto requested=buffer.size();
        receive();
        // Drain old frames before applying a command. Freeze the source
        // between quanta so resume preserves oscillator and effect state.
        while (!buffer.empty()) {
            if (read==filled) {
                if (hold && (state.running || changed)) {
                    state.paused=true;
                    state.serial=controlSerial;
                    std::fill(buffer.begin(),buffer.end(),Pair{});
                    break;
                }
                if (state.paused) {
                    state.paused=false;
                    state.serial=controlSerial;
                }
                render(source);
            }
            const auto n=std::min<std::size_t>(buffer.size(),filled-read);
            std::copy_n(block.data()+read,n,buffer.data());
            read+=static_cast<unsigned>(n);
            buffer=buffer.subspan(n);
        }
        const auto load = double(clockNs()-begin)*rate/(1e9*double(requested));
        state.buffered = filled-read;
        ++state.calls;
        state.late += load>1;
        state.underruns += underrun;
        state.maxLoad = std::max(state.maxLoad,load);
        state.meanLoad += (load-state.meanLoad)/double(state.calls);
        if (!reports.push(state)) ++state.dropped;
    }
};
}
