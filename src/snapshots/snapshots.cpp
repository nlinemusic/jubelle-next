#include "snapshots.h"
#include <algorithm>
#include <chrono>
#include <exception>
#include <unordered_set>

namespace jubelle::snapshots {
static_assert(std::atomic<Root*>::is_always_lock_free && std::atomic<Link*>::is_always_lock_free &&
              std::atomic<Word>::is_always_lock_free && std::atomic<bool>::is_always_lock_free);

// Odd serials reserve a ticket, even nonzero serials denote stable metadata.
// Diagnostics only read atomics, never dereference a borrowed root.
struct alignas(64) Ticket {
    std::atomic<Word> serial{}, kind{}, start{}, revision{}, born{}, size{}, logged{};
};
struct Root final : Work {
    bool retired{};
    alignas(64) Document::Commit commit;
    Document& doc;
    Word born{};
    Word base{};
    alignas(64) std::atomic<Word> refs{1};
    std::atomic<Payload*> cache{};
    Root(Document& d, Document::Commit c) : commit(std::move(c)), doc(d) {
        ++doc.outstanding;
        base = doc.generation;
        bytes = sizeof(Root) + commit.exclusiveBytes;
    }
    ~Root() override { delete cache.load(); --doc.outstanding; }
    void drop() noexcept {
        if (refs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
            // Acquire on the decrement subsumes the acquire fence on the zero path.
            doc.enqueue(this);
        }
    }
    void run() noexcept override {
        if (!retired) {
            delete this;
            return;
        }
        // SC scan after queue handoff and cell exchange. If validation preceded
        // exchange, announce precedes scan. A clear then implies a counted pin.
        for (auto& hazard : doc.hazards) {
            if (hazard.pointer.load() == this) {
                doc.enqueue(this);
                return;
            }
        }
        retired = false;
        drop();
    }
};

Ticket* Document::track(Root* p, Word kind, std::size_t& hint) noexcept {
    // An index is only a locality hint. A moved handle can still own the
    // preferred ticket, so every use must reserve a fresh serial by CAS.
    std::size_t cursor = hint < capacity ? hint : 0;
    for (std::size_t n = 0; n < capacity; ++n) {
        auto index = cursor;
        if (++cursor == capacity) cursor = 0;
        auto& t = tickets[index];
        Word old = t.serial.load();
        if ((old & 3U) || !t.serial.compare_exchange_strong(old, old + 1)) continue;
        hint = index;
        t.kind = kind;
        t.start = services.milliseconds();
        t.revision = p->commit.revision;
        t.born = p->born;
        t.size = p->commit.exclusiveBytes;
        t.serial = old + 2;
        return &t;
    }
    ++overflow;
    return nullptr;
}
Handle::Handle(Root* p, Word kind) noexcept : root(p) {
    if (p) {
        p->refs.fetch_add(1, std::memory_order_relaxed);
        static thread_local std::size_t copyHint{};
        ticket = p->doc.track(p, kind, copyHint);
    }
}
Handle::Handle(const Handle& h) noexcept : Handle(h.root, h.ticket ? h.ticket->kind.load() : 0) {}
Handle::Handle(Handle&& h) noexcept
    : root(std::exchange(h.root, nullptr)), ticket(std::exchange(h.ticket, nullptr)) {}
Handle& Handle::operator=(Handle h) noexcept {
    std::swap(root, h.root);
    std::swap(ticket, h.ticket);
    return *this;
}
Handle::~Handle() {
    if (root) {
        if (ticket) ticket->serial.fetch_add(2);
        else --root->doc.overflow;
        root->drop();
    }
}
Handle Handle::forJob(Word kind) const noexcept { return Handle(root, kind); }
Word Handle::revision() const noexcept { return root->commit.revision; }
const void* Handle::model() const noexcept { return root->commit.model.get(); }
const void* Handle::derived() const noexcept {
    auto* p = root->cache.load(std::memory_order_acquire);
    return p ? p->get() : nullptr;
}
const void* Handle::install(Payload result) const {
    if (!result) std::terminate();
    auto candidate = std::make_unique<Payload>(std::move(result));
    Payload* expected = nullptr;
    if (root->cache.compare_exchange_strong(expected, candidate.get())) {
        return candidate.release()->get();
    }
    return expected->get();
}

Document::Document(Services& s, std::size_t n)
    : services(s), tickets(std::make_unique<Ticket[]>(n)), capacity(n) {
    if (!n) std::terminate();
    for (std::size_t i = 0; i < hazards.size(); ++i)
        hazards[i].hint = i * (n / hazards.size()) + std::min(i, n % hazards.size());
}
Document::~Document() {
    if (cell.load() || queued.load() || outstanding.load()) std::terminate();
}
void Document::requireEditor() const noexcept {
    if (editor != std::this_thread::get_id() || closed || delivering) std::terminate();
}
void Document::subscribe(Subscriber& s) {
    requireEditor();
    subscribers.push_back(&s);
}
Document::Draft::~Draft() { if (value) value->drop(); }
Document::Draft Document::prepare(Commit c) {
    requireEditor();
    if (!c.model) std::terminate();
    Draft draftGuard(new Root(*this, std::move(c)));
    auto* previous = cell.load();
    if (previous && draftGuard.value->commit.derivedProvenUnaffected) {
        if (auto* cache = previous->cache.load()) draftGuard.value->cache = new Payload(*cache);
    }
    return Draft(std::exchange(draftGuard.value, nullptr));
}
void Document::publish(Draft&& draft) noexcept {
    requireEditor();
    auto* next = std::exchange(draft.value, nullptr);
    if (!next || &next->doc != this || next->base != generation) std::terminate();
    ++generation;
    next->born = services.milliseconds();
    auto* old = cell.exchange(next);
    if (old) {
        old->retired = true;
        enqueue(old);
    }
    delivering = true;
    for (auto* subscriber : subscribers)
        subscriber->record({next->commit.revision, next->commit.dirty, next->commit.summary});
    delivering = false;
}
void Document::close() noexcept {
    requireEditor();
    closed = true;
    services.cancelJobs();
    if (auto* old = cell.exchange(nullptr)) {
        old->retired = true;
        enqueue(old);
    }
    services.dropHistory();
}
Handle Document::acquire(Reader reader) noexcept {
    if (reader.slot >= hazards.size()) std::terminate();
    auto& hazard = hazards[reader.slot];
    if (hazard.busy.test_and_set()) std::terminate();
    auto& slot = hazard.pointer;
    for (;;) {
        auto* p = cell.load();
        if (reader.checkpoint) reader.checkpoint(0);
        slot.store(p);
        if (reader.checkpoint) reader.checkpoint(1);
        auto* validated = cell.load();
        if (p != validated) {
            slot.store(nullptr);
            continue;
        }
        if (reader.checkpoint) reader.checkpoint(2);
        Handle pin;
        if (validated) validated->refs.fetch_add(1, std::memory_order_relaxed);
        // The counted pin protects the root through diagnostics. Only the
        // reader's exclusive claim on the hint remains until busy is cleared.
        slot.store(nullptr);
        if (reader.checkpoint) reader.checkpoint(3);
        pin.root = validated;
        if (validated) pin.ticket = track(validated, reader.kind, hazard.hint);
        hazard.busy.clear(std::memory_order_release);
        return pin;
    }
}
void Document::accountHistory(const Handle& h) noexcept {
    requireEditor();
    if (!h || &h.root->doc != this) std::terminate();
    services.chargeHistory(h.revision(), h.root->commit.exclusiveBytes);
}

// Intrusive many-producer, one-consumer FIFO. A producer owns its predecessor's
// link until the store. Consumer never waits for an incomplete link. Appending
// the sentinel detaches the last item before recycling or destroying it.
void Document::link(Link* item) noexcept {
    item->next = nullptr;
    tail.exchange(item)->next.store(item);
}
Work* Document::pop() noexcept {
    if (head == &stub) {
        auto* next = stub.next.load();
        if (!next) return nullptr;
        head = next;
    }
    if (head == tail.load()) link(&stub);
    auto* next = head->next.load();
    if (!next) return nullptr;
    return static_cast<Work*>(std::exchange(head, next));
}
constexpr Word threshold = 64'000'000;
void Document::enqueue(Work* item) noexcept {
    if (!queued.fetch_add(1)) since = services.milliseconds();
    if (bytes.fetch_add(item->bytes) + item->bytes > threshold) raised = true;
    link(item);
    services.schedule(raised.load());
}
void Document::batch() noexcept {
    using Clock = std::chrono::steady_clock;
    auto end = Clock::now() + std::chrono::milliseconds(1);
    Word budget = std::min<Word>(10000, queued.load());
    while (budget-- && Clock::now() < end) {
        auto* item = pop();
        if (!item) break;
        bytes.fetch_sub(item->bytes);
        item->run();
        queued.fetch_sub(1);
    }
    if (!queued.load()) {
        raised = false;
        return;
    }
    const auto now = services.milliseconds();
    const auto age = now - std::min(now, since.load());
    if (age > 2000 || bytes.load() > threshold) raised = true;
    else if (age < 1000 && bytes.load() < threshold / 2) raised = false;
    services.schedule(raised.load());
}
Metrics Document::inspect() {
    Metrics m{};
    std::unordered_set<Word> revisions;
    auto now = services.milliseconds();
    auto* current = cell.load();
    // Only this consumer can free a retired cell.
    if (current) {
        revisions.insert(current->commit.revision);
        m.oldestMs = now - std::min(now, current->born);
    }
    for (std::size_t i = 0; i < capacity; ++i) {
        auto& t = tickets[i];
        auto serial = t.serial.load();
        if ((serial & 3U) != 2) continue;
        Word rev = t.revision, born = t.born, size = t.size, start = t.start, kind = t.kind;
        if (serial != t.serial.load()) continue;
        if (revisions.insert(rev).second) m.exclusiveBytes += size;
        m.oldestMs = std::max(m.oldestMs, now - std::min(now, born));
        if (now > start && now - start > 600000 && t.logged.exchange(serial) != serial)
            services.infoLongHold(kind);
    }
    m.untracked = overflow.load();
    m.live = revisions.size();
    m.queued = queued.load();
    m.queueBytes = bytes.load();
    return m;
}
} // namespace jubelle::snapshots
