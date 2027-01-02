#pragma once
#include "mix.h"
#include <compare>
#include <functional>
#include <queue>
#include <vector>

namespace jubelle::mix {
// Provisional SPEC-070 channel subset. Indices follow score list order.
// The main mix is the implicit last destination, never an edge source.
struct Channel {
    Controls controls;
    bool solo{};
    unsigned latency{}; // supplied input has already incurred this delay
};
enum class Tap { output, pre, post };
struct Route {
    std::size_t from, to;
    Tap tap{Tap::output};
    double sendDb{};
};
struct Revision {
    std::uint64_t document, build;
    auto operator<=>(const Revision&) const = default;
};
enum class Error { none, invalid, duplicateOutput, feedback, delayLimit, stale };
struct Verdict {
    Error error{};
    std::vector<std::size_t> cycle;
};

class Router {
    struct Feed {
        std::size_t from;
        Tap tap;
        Ramp weight;
        std::vector<Pair> delay;
        std::size_t pos{};
        Pair apply(const Signal& source) noexcept {
            Pair x = tap==Tap::pre ? source.pre : source.post;
            if (!delay.empty()) {
                std::swap(x,delay[pos]);
                if (++pos==delay.size()) pos=0;
            }
            if (tap==Tap::output) return x;
            const auto gain = weight.next();
            return {float(x.left*gain),float(x.right*gain)};
        }
    };
    struct Node {
        Strip strip;
        Signal sample{};
        std::vector<Feed> inputs;
        std::vector<Pair> direct;
        std::size_t cursor{};
        unsigned arrival{};
        bool heard{};
        Pair sum(const std::vector<Node>& all) noexcept {
            double left=0, right=0;
            for (auto& f : inputs) {
                auto v=f.apply(all[f.from].sample);
                left+=v.left;
                right+=v.right;
            }
            return {float(left),float(right)};
        }
    };
    std::vector<Node> nodes;
    std::vector<std::size_t> order, renderOrder;
    std::vector<std::pair<std::size_t,std::size_t>> slots;
    Revision stamp{};
    unsigned rate{};

    Verdict plan(unsigned hz, std::span<const Channel> channels,
                 std::span<const Route> routes) {
        const auto main=channels.size();
        if (hz<8000 || hz>384000) return {Error::invalid,{}};
        rate=hz;
        nodes.resize(main+1);
        std::vector<std::vector<std::size_t>> out(main+1);
        std::vector<std::size_t> pending(main+1);
        std::vector<bool> hasOutput(main);
        for (auto e : routes) {
            if (e.from>=main || e.to>main ||
                (e.tap!=Tap::output && e.tap!=Tap::pre && e.tap!=Tap::post))
                return {Error::invalid,{}};
            if (e.tap==Tap::output) {
                if (hasOutput[e.from]) return {Error::duplicateOutput,{}};
                hasOutput[e.from]=true;
            }
            out[e.from].push_back(e.to);
            auto& feeds=nodes[e.to].inputs;
            slots.emplace_back(e.to,feeds.size());
            auto& f=feeds.emplace_back();
            f.from=e.from;
            f.tap=e.tap;
            f.weight.reset(e.tap==Tap::output ? 1 : level(e.sendDb));
            ++pending[e.to];
        }
        std::priority_queue<std::size_t,std::vector<std::size_t>,std::greater<>> ready;
        for (std::size_t i=0; i<=main; ++i) if (!pending[i]) ready.push(i);
        while (!ready.empty()) {
            auto i=ready.top();
            ready.pop();
            order.push_back(i);
            for (auto dest:out[i]) if (!--pending[dest]) ready.push(dest);
        }
        if (order.size()!=nodes.size()) {
            // Every residual node has at least one residual predecessor.
            // Follow predecessors until a vertex repeats, then discard the tail.
            std::vector<std::size_t> seen(nodes.size(),nodes.size()), path;
            std::size_t i=0;
            while (!pending[i]) ++i;
            while (seen[i]==nodes.size()) {
                seen[i]=path.size();
                path.push_back(i);
                for (auto& f:nodes[i].inputs)
                    if (pending[f.from]) { i=f.from; break; }
            }
            path.push_back(i);
            std::reverse(path.begin()+std::ptrdiff_t(seen[i]),path.end());
            path.erase(path.begin(),path.begin()+std::ptrdiff_t(seen[i]));
            return {Error::feedback,std::move(path)};
        }

        std::vector<bool> upstream(main+1), downstream(main+1), reachesMain(main+1);
        reachesMain[main]=true;
        bool any=false;
        for (std::size_t i=0; i<main; ++i)
            if (channels[i].solo) upstream[i]=downstream[i]=any=true;
        for (auto it=order.rbegin(); it!=order.rend(); ++it) {
            const auto i=*it;
            for (auto& f:nodes[i].inputs) {
                if (upstream[i]) upstream[f.from]=true;
                if (reachesMain[i]) reachesMain[f.from]=true;
            }
        }
        for (auto i:order) {
            // Keep the full graph for validation and diagnostics. A stopped
            // stream rebuilds its graph before any disconnected bus can
            // become audible, so no delay history is needed for that bus.
            if (reachesMain[i]) renderOrder.push_back(i);
            auto& node=nodes[i];
            for (auto& f:node.inputs) {
                node.arrival=std::max(node.arrival,nodes[f.from].arrival);
                if (downstream[f.from]) downstream[i]=true;
            }
            if (reachesMain[i]) for (auto& f:node.inputs) f.delay.resize(node.arrival-nodes[f.from].arrival);
            if (i==main) continue;
            if (reachesMain[i]) node.direct.resize(node.arrival);
            auto c=channels[i];
            // No hosted inserts here. Only leaf sources may declare latency.
            if (c.latency && !node.inputs.empty()) return {Error::invalid,{}};
            if (c.latency>rate-node.arrival) return {Error::delayLimit,{}};
            node.arrival+=c.latency;
            node.heard=!any || upstream[i] || (downstream[i] && reachesMain[i]);
            c.controls.audible=c.controls.audible && node.heard;
            node.strip.set(targets(c.controls));
        }
        return {};
    }

public:
    // Worker only, before starting a stream. An invalid candidate leaves the
    // previously prepared routing and its delay lines completely untouched.
    Verdict prepare(Revision rev, unsigned hz, std::span<const Channel> channels,
                    std::span<const Route> routes) {
        if (rate && rev<=stamp) return {Error::stale,{}};
        Router candidate;
        auto v=candidate.plan(hz,channels,routes);
        if (v.error==Error::none) {
            candidate.stamp=rev;
            *this=std::move(candidate);
        }
        return v;
    }
    unsigned latency() const noexcept { return rate ? nodes.back().arrival : 0; }
    std::span<const std::size_t> sequence() const noexcept { return order; }
    bool audible(std::size_t i) const noexcept { return i<nodes.size() && nodes[i].heard; }

    // RT, at a quantum boundary. Gain is computed on the worker.
    bool adjustSend(std::size_t index, double gain) noexcept {
        if (index>=slots.size() || !std::isfinite(gain) || gain<0 || gain>linear(12)) return false;
        auto [to,slot]=slots[index];
        auto& f=nodes[to].inputs[slot];
        if (f.tap==Tap::output) return false;
        f.weight.change(gain,rate/100);
        return true;
    }
    Pair process(std::span<const Pair> sources) noexcept {
        if (!rate || sources.size()!=nodes.size()-1) return {};
        for (auto i:renderOrder) {
            auto& n=nodes[i];
            auto v=n.sum(nodes);
            if (i==sources.size()) return v;
            auto input=sources[i];
            if (!n.direct.empty()) {
                std::swap(input,n.direct[n.cursor]);
                if (++n.cursor==n.direct.size()) n.cursor=0;
            }
            v.left+=input.left;
            v.right+=input.right;
            n.sample=n.strip.process(v);
        }
        return {};
    }
};
}
