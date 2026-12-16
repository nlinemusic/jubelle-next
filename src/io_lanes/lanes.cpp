#include <jubelle/io_lanes.h>
#include <bit>

namespace jubelle::io {
namespace {
// [confirm] SPEC-002-R-64 / SPEC-002-R-68: exclusive deadlines in ns.
constexpr Time intentLimit = 2'000'000'000;
constexpr Time hostLimit = 500'000'000;

Lane route(Stage stage) noexcept {
    switch (stage) {
    case Stage::intent:
    case Stage::record: return Lane::journal;
    case Stage::prepare:
    case Stage::decode:
    case Stage::scan: return Lane::worker;
    default: return Lane::bulk;
    }
}
} // namespace

bool Port::post(Id id, Id bit, Id payload) noexcept {
    const unsigned tail = tail_.load();
    const unsigned next = (tail + 1U) % 65U;
    if (next == head_.load()) return false;
    events_[tail] = {id, bit, payload, clock_.monotonic_ns()};
    tail_.store(next);
    return true;
}

bool Port::pop(Event& event) noexcept {
    const unsigned head = head_.load();
    if (head == tail_.load()) return false;
    event = events_[head];
    head_.store((head + 1U) % 65U);
    return true;
}

Id Lanes::submit(Request request) noexcept {
    const bool journal = request.job == Job::append || request.job == Job::flush;
    if (closing_) return 0;
    const Id ordinary = count_ - (entries_.back().work.id ? 1U : 0U);
    const bool reserve = !journal && ordinary >= 112;
    if (reserve && request.job != Job::save) return 0;
    if (request.job == Job::process && request.processBudgetNs <= 0) return 0;
    for (auto& entry : entries_) {
        if (entry.work.id || (&entry == &entries_.back()) != reserve) continue;
        Stage stage = journal ? Stage::record : Stage::bulk;
        if (request.job == Job::save || request.job == Job::process) stage = Stage::hosts;
        if (request.job == Job::scan) stage = Stage::scan;
        const Id id = ++serial_;
        entry = {{id, request, stage}, id, request.hosts, id, clock_.monotonic_ns()};
        ++count_;
        if (stage == Stage::hosts && request.hosts) services_.send(id, request.hosts);
        return id;
    }
    if (journal) degraded(request.file, Result::failed, {platform::IoErrc::busy, 0});
    return 0;
}

void Lanes::deliver(Port& port) noexcept {
    Event event{};
    for (unsigned i = 0; i < 64 && port.pop(event); ++i) {
        if (!event.id) {
            services_.receive(event);
            continue;
        }
        for (auto& e : entries_) {
            if (e.work.id != event.id || e.work.stage != Stage::hosts) continue;
            const auto request = e.work.request;
            const Time limit = request.job == Job::save ? hostLimit : request.processBudgetNs;
            if (event.timestamp - e.start < limit && std::has_single_bit(event.hostBit)
                && (event.hostBit & e.missing)) {
                e.missing &= ~event.hostBit;
                services_.receive(event);
            }
            break;
        }
    }
}

bool Lanes::pump(Lane lane) noexcept {
    auto& mail = mail_[static_cast<unsigned>(lane)];
    if (mail.state.load() != State::ready) return false;
    if (mail.work.stage == Stage::intent && clock_.monotonic_ns() - mail.started >= intentLimit)
        mail.step = {};
    else mail.step = services_.run(lane, mail.work);
    mail.completed = clock_.monotonic_ns();
    mail.state.store(State::done);
    return true;
}

void Lanes::degraded(Id file, Result reason, platform::IoError error) noexcept {
    if (!recovery_) services_.recoveryNotice(true, reason, error);
    recovery_ = ++serial_;
    services_.retryFreshBase(file, recovery_);
}

void Lanes::recovered(Id generation) noexcept {
    if (!generation || generation != recovery_) return;
    recovery_ = 0;
    services_.recoveryNotice(false, Result::ok, {});
}

// SPEC-010-R-41 step 8a / SPEC-020-R-60 step 3: failed safety copies
// never veto an explicit save. Retain any outstanding journal borrow.
void Lanes::bypass(Entry& e, Result reason, platform::IoError error) noexcept {
    degraded(e.work.request.file, reason, error);
    e.lateIntent = e.active;
    e.active = false;
    e.work.stage = Stage::replace;
    e.order = ++serial_;
}

void Lanes::complete(Entry& e, Result result, platform::IoError error) noexcept {
    services_.finish(e.work, result, error);
    e.finished = true;
    if (!e.lateIntent) retire(e);
}

void Lanes::retire(Entry& e) noexcept {
    services_.retired(e.work.id);
    e = {};
    --count_;
}

void Lanes::advance(Entry& e, Step step) noexcept {
    if (!step.status) {
        if (e.work.stage == Stage::intent) return bypass(e, Result::failed, step.status.error());
        if (e.work.stage == Stage::record || e.work.request.job == Job::checkpoint)
            degraded(e.work.request.file, Result::failed, step.status.error());
        return complete(e, Result::failed, step.status.error());
    }
    if (step.pending) {
        e.order = ++serial_; // yield to unrelated files
        return;
    }
    switch (e.work.stage) {
    case Stage::prepare: e.work.stage = Stage::stageFile; break;
    case Stage::stageFile:
        e.work.stage = Stage::intent;
        e.start = clock_.monotonic_ns();
        break;
    case Stage::intent: e.work.stage = Stage::replace; break;
    case Stage::bulk:
        if (e.work.request.job == Job::load) e.work.stage = Stage::decode;
        else if (e.work.request.job == Job::checkpoint) e.work.stage = Stage::record;
        else return complete(e, Result::ok);
        break;
    default: return complete(e, Result::ok);
    }
    e.order = ++serial_;
    e.journalOrder = e.order;
}

bool Lanes::eligible(const Entry& e) const noexcept {
    // Reserve bulk destinations from initial submission through adoption.
    // Journal dependencies enter journal FIFO only once bytes are staged.
    for (const auto& prior : entries_) {
        if (!prior.work.id || prior.finished || prior.work.request.file != e.work.request.file) continue;
        if (route(e.work.stage) == Lane::journal) {
            if (route(prior.work.stage) == Lane::journal && prior.journalOrder < e.journalOrder) return false;
        } else if (prior.work.id < e.work.id && prior.work.request.job != Job::append
                   && prior.work.request.job != Job::flush) return false;
    }
    return true;
}

void Lanes::tick() noexcept {
    for (auto& mail : mail_) {
        if (mail.state.load() != State::done) continue;
        for (auto& e : entries_) {
            if (e.work.id != mail.work.id) continue;
            if (mail.work.stage == Stage::intent && e.lateIntent) {
                e.lateIntent = false;
                if (e.finished) retire(e);
                break;
            }
            e.active = false;
            if (e.work.stage == Stage::intent && mail.completed - e.start >= intentLimit)
                bypass(e, Result::timeout);
            else advance(e, mail.step);
            break;
        }
        mail.state.store(State::idle);
    }
    const Time now = clock_.monotonic_ns();
    for (auto& e : entries_) {
        if (!e.work.id || e.finished) continue;
        if (e.work.stage == Stage::intent && now - e.start >= intentLimit) {
            bypass(e, Result::timeout);
        } else if (e.work.stage == Stage::hosts) {
            const auto request = e.work.request;
            if (request.job == Job::process) {
                if (!e.missing) complete(e, Result::ok);
                else if (now - e.start >= request.processBudgetNs) complete(e, Result::timeout);
            } else if ((!e.missing || now - e.start >= hostLimit) && eligible(e)) {
                const auto status = services_.snapshot(e.work.id, e.missing);
                if (!status) complete(e, Result::failed, status.error());
                else e.work.stage = Stage::prepare;
            }
        }
    }
    for (unsigned i = 0; i < mail_.size(); ++i) {
        auto& mail = mail_[i];
        if (mail.state.load() != State::idle) continue;
        Entry* next = nullptr;
        for (auto& e : entries_) {
            if (!e.work.id || e.finished || e.active || e.work.stage == Stage::hosts
                || static_cast<unsigned>(route(e.work.stage)) != i) continue;
            if ((!next || e.order < next->order) && eligible(e)) next = &e;
        }
        if (!next) continue;
        next->active = true;
        mail.work = next->work;
        mail.started = next->start;
        mail.state.store(State::ready);
    }
}
} // namespace jubelle::io
