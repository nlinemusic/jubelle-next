#include <jubelle/io_lanes.h>
#include <bit>
#include <algorithm>

namespace jubelle::io {
namespace {
// [confirm] SPEC-002-R-64 / SPEC-002-R-68: exclusive deadlines in ns.
constexpr Time intentLimit = 2'000'000'000;
constexpr Time hostLimit = 500'000'000;

Lane route(Stage stage) noexcept {
    switch (stage) {
    case Stage::segment:
    case Stage::checkpointBegin:
    case Stage::intent:
    case Stage::record: return Lane::journal;
    case Stage::encodeBase:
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

JournalBudget& JournalBudget::process() noexcept {
    static JournalBudget shared;
    return shared;
}

bool JournalBudget::charge(Id bytes) noexcept {
    if (!bytes) return true;
    Id used = used_.load();
    // Bound contention on E just like capacity pressure. Test by subtraction
    // before addition, even for an untrusted maximum-width estimate.
    for (unsigned attempt = 0; attempt < 8 && bytes <= limit_ - used; ++attempt) {
        if (used_.compare_exchange_strong(used, used + bytes)) return true;
    }
    return false;
}

Id Lanes::submit(Request request) noexcept {
    const bool journal = request.job == Job::append || request.job == Job::flush;
    if (closing_) return 0;
    const Id ordinary = count_ - (entries_[saveSlot].work.id ? 1U : 0U);
    const bool reserve = !journal && ordinary >= 112;
    if (reserve && request.job != Job::save) return 0;
    if (request.job == Job::process && request.processBudgetNs <= 0) return 0;
    for (unsigned i = 0; i <= saveSlot; ++i) {
        auto& entry = entries_[i];
        if (entry.work.id || (&entry == &entries_[saveSlot]) != reserve) continue;
        if (journal && !budget_.charge(request.journalBytes)) break;
        Stage stage = journal ? Stage::record : Stage::bulk;
        if (request.job == Job::save || request.job == Job::process) stage = Stage::hosts;
        if (request.job == Job::output || request.job == Job::checkpoint ||
            request.job == Job::journalSpace) stage = Stage::preflight;
        if (request.job == Job::scan) stage = Stage::scan;
        const Id id = ++serial_;
        entry = {{id, request, stage}, id, request.hosts, id, clock_.monotonic_ns()};
        if (journal) entry.charged = request.journalBytes;
        ++count_;
        // Supersede an unfinished rotation rather than letting a pending
        // segment acknowledgement hold a new save intent behind it.
        if (request.job == Job::save && runningRetries_) {
            for (unsigned n = 0; n < retrySlots; ++n) {
                if (entries_[retryStart + n].work.id && retries_[n].file == request.file)
                    retries_[n].generation = ++serial_;
            }
        }
        if (stage == Stage::hosts && request.hosts) {
            // SPEC-010-R-52: queue time must not consume the host deadline.
            entry.awaitingTurn = request.job == Job::save && !eligible(entry);
            if (!entry.awaitingTurn) services_.send(id, request.hosts);
        }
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
            if (e.work.id != event.id || e.awaitingTurn || e.work.stage != Stage::hosts) continue;
            const auto request = e.work.request;
            const Time limit = request.job == Job::save ? hostLimit : request.processBudgetNs;
            if (event.timestamp >= e.start && event.timestamp - e.start < limit && std::has_single_bit(event.hostBit)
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
    else if (mail.work.stage == Stage::preflight) mail.space = services_.capacity(mail.work);
    else mail.step = services_.run(lane, mail.work);
    mail.completed = clock_.monotonic_ns();
    mail.state.store(State::done);
    return true;
}

// [confirm] SPEC-002-R-140: fail closed on an unknown capacity or estimate.
// SPEC-020-R-58: decimal MB, advisory only. A healthy observation cannot
// dismiss the safety-copy notice while a failed journal still needs repair.
Step Lanes::preflight(Work work, Capacity space, bool retry) noexcept {
    if (space.query.status && space.query.pending) return space.query;
    const auto job = work.request.job;
    if (space.query.status && space.available && job != Job::output) {
        const bool low = *space.available < 500'000'000;
        if (low != lowSpace_ && !recoveryPending())
            services_.recoveryNotice(low, low ? Result::failed : Result::ok,
                                     low ? platform::IoError{platform::IoErrc::disk_full, 0} : platform::IoError{});
        lowSpace_ = low;
        if (job == Job::journalSpace) return {};
    }
    const auto estimate = work.request.estimatedBytes ? work.request.estimatedBytes : space.estimate;
    if (!space.query.status || !space.available || !estimate) {
        if (!retry) services_.spaceError(work, "Jubelle couldn't check whether there's enough disk space. "
                                   "Check the drive and try again.");
        if (!space.query.status) return {space.query.status.error()};
        return {platform::IoError{platform::IoErrc::not_supported, 0}};
    }
    if (*space.available < *estimate) {
        if (!retry) services_.spaceError(work, job == Job::output
            ? "There isn't enough disk space to export. Free some space or choose another drive."
            : "There isn't enough disk space for a safety copy. Free some space on the drive.");
        return {platform::IoError{platform::IoErrc::disk_full, 0}};
    }
    return {};
}

// [confirm] SPEC-020-R-53: 100 ms initial delay, doubling to 30 s.
// Repeated edits during an outage invalidate a snapshot without postponing
// the next attempt. The table is independent of admission pressure.
void Lanes::track(Retry& r, Id file) noexcept {
    ++affected_;
    r = {file, ++serial_, clock_.monotonic_ns(), 100'000'000};
}

void Lanes::degraded(Id file, Result reason, platform::IoError error) noexcept {
    if (!lowSpace_ && !recoveryPending()) services_.recoveryNotice(true, reason, error);
    Retry* free = nullptr;
    for (auto& r : retries_) {
        if (!r.generation && !free) free = &r;
        if (r.generation && r.file == file) {
            r.generation = ++serial_;
            return;
        }
    }
    if (free && !overflow_) track(*free, file);
    else {
        overflow_ = true;
        services_.markDeferred({file, clock_.monotonic_ns(), 100'000'000});
    }
}

void Lanes::retryTick(Time now) noexcept {
    if (closing_ || !recoveryPending()) return;
    Retry* idle = nullptr;
    for (unsigned n = 0; n < retrySlots; ++n) {
        const unsigned i = (cursor_ + n) % retrySlots;
        auto& r = retries_[i];
        if (!r.generation && overflow_) {
            Deferred next;
            if (services_.takeDeferred(next)) {
                ++affected_;
                r = {next.file, ++serial_, next.since, next.delay};
            } else {
                overflow_ = false;
                if (!lowSpace_ && !affected_) services_.recoveryNotice(false, Result::ok, {});
            }
            return;
        }
        auto& e = entries_[retryStart + i];
        if (!r.generation || e.work.id) continue;
        if (!idle) idle = &r;
        if (now - r.since < r.delay) continue;
        bool fenced = false;
        for (const auto& prior : entries_) {
            if (prior.work.id && prior.work.request.file == r.file &&
                (prior.lateIntent || prior.work.request.job == Job::save)) fenced = true;
        }
        if (fenced) continue;
        const Id id = ++serial_;
        e = {{id, {Job::checkpoint, r.file}, Stage::preflight}, id, r.generation, id};
        cursor_ = (i + 1) % retrySlots;
        ++runningRetries_;
        const auto capture = services_.captureBase(r.file, id);
        if (!capture) advanceRetry(e, {capture});
        return; // bound snapshot work per editor turn
    }
    // SPEC-020-R-53: all resident files may be in backoff or waiting
    // for saves. Inspect one deferred file per turn without moving a live
    // snapshot or resetting the displaced file's retry deadline.
    if (overflow_ && idle) {
        Deferred next;
        if (!services_.takeDeferred(next)) overflow_ = false;
        else if (now - next.since < next.delay) services_.markDeferred(next);
        else {
            services_.markDeferred({idle->file, idle->since, idle->delay});
            *idle = {next.file, ++serial_, next.since, next.delay};
        }
    }
}

void Lanes::advanceRetry(Entry& e, Step step) noexcept {
    auto& r = retries_[static_cast<unsigned>(&e - entries_.data()) - retryStart];
    const bool current = e.missing == r.generation;
    if (step.status && current && !closing_) {
        e.order = ++serial_;
        if (step.pending) return;
        e.journalOrder = e.order;
        switch (e.work.stage) {
        case Stage::preflight: e.work.stage = Stage::encodeBase; return;
        case Stage::encodeBase: e.work.stage = Stage::durableBase; return;
        case Stage::durableBase: e.work.stage = Stage::segment; return;
        case Stage::segment: e.work.stage = Stage::checkpointBegin; return;
        default: break;
        }
    }
    services_.retired(e.work.id);
    e = {};
    --runningRetries_;
    if (step.status && current && !closing_) {
        r = {};
        --affected_;
        if (!lowSpace_ && !recoveryPending()) services_.recoveryNotice(false, Result::ok, {});
    } else {
        r.since = clock_.monotonic_ns();
        if (!step.status) r.delay = std::min<Time>(30'000'000'000, r.delay * 2);
        // Only swap retired attempts. A permanently failing group cannot
        // monopolize all slots, and no in-flight generation can migrate.
        if (overflow_ && !closing_) {
            Deferred next;
            if (services_.takeDeferred(next)) {
                services_.markDeferred({r.file, r.since, r.delay});
                r = {next.file, ++serial_, next.since, next.delay};
            } else overflow_ = false;
        }
    }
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
    budget_.release(e.charged);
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
    case Stage::preflight:
        if (e.work.request.job == Job::journalSpace) return complete(e, Result::ok);
        e.work.stage = Stage::bulk;
        break;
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
    if (e.work.stage == Stage::intent || e.work.stage == Stage::record) {
        const Id bytes = e.work.request.journalBytes;
        if (!budget_.charge(bytes)) {
            const platform::IoError busy{platform::IoErrc::busy, 0};
            if (e.work.stage == Stage::intent) return bypass(e, Result::failed, busy);
            degraded(e.work.request.file, Result::failed, busy);
            return complete(e, Result::failed, busy);
        }
        e.charged = bytes;
    }
    e.order = ++serial_;
    e.journalOrder = e.order;
}

bool Lanes::eligible(const Entry& e) const noexcept {
    // Reserve bulk destinations from initial submission through adoption.
    // Standalone process waits never acquire a file destination.
    // Journal dependencies enter journal FIFO only once bytes are staged.
    for (const auto& prior : entries_) {
        if (!prior.work.id || prior.finished || prior.work.request.file != e.work.request.file) continue;
        if (route(e.work.stage) == Lane::journal) {
            if (route(prior.work.stage) == Lane::journal && prior.journalOrder < e.journalOrder) return false;
        } else if (&prior < &entries_[retryStart] && prior.work.id < e.work.id && prior.work.request.job != Job::append
                   && prior.work.request.job != Job::flush && prior.work.request.job != Job::process) return false;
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
            if (mail.work.stage == Stage::preflight) {
                const auto slot = static_cast<unsigned>(&e - entries_.data());
                const bool retry = slot >= retryStart;
                const bool stale = retry && (closing_ || retries_[slot - retryStart].generation != e.missing);
                mail.step = stale ? Step{} : preflight(mail.work, mail.space, retry);
            }
            if (&e >= &entries_[retryStart]) advanceRetry(e, mail.step);
            else if (e.work.stage == Stage::intent && mail.completed - e.start >= intentLimit)
                bypass(e, Result::timeout);
            else advance(e, mail.step);
            break;
        }
        mail.state.store(State::idle);
    }
    const Time now = clock_.monotonic_ns();
    for (unsigned i = 0; i < retrySlots && runningRetries_; ++i) {
        auto& retry = entries_[retryStart + i];
        if (retry.work.id && !retry.active && (closing_ || retry.missing != retries_[i].generation))
            advanceRetry(retry, {});
    }
    retryTick(now);
    for (auto& e : entries_) {
        if (!e.work.id || e.finished) continue;
        if (e.work.stage == Stage::intent && now - e.start >= intentLimit) {
            bypass(e, Result::timeout);
        } else if (e.work.stage == Stage::hosts) {
            const auto request = e.work.request;
            if (request.job == Job::process) {
                if (!e.missing) complete(e, Result::ok);
                else if (now - e.start >= request.processBudgetNs) complete(e, Result::timeout);
            } else if (e.awaitingTurn) {
                if (!eligible(e)) continue;
                e.awaitingTurn = false;
                e.start = clock_.monotonic_ns();
                services_.send(e.work.id, request.hosts);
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
