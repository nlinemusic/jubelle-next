#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

namespace jubelle::snapshots {
using Word = std::uint64_t;
using Payload = std::shared_ptr<const void>;
struct Services {
    virtual ~Services() = default;
    virtual Word milliseconds() noexcept = 0;
    // Coalesced executor signal only. Never execute inline. Thread safe.
    virtual void schedule(bool preparation) noexcept = 0;
    virtual void cancelJobs() noexcept = 0;
    virtual void dropHistory() noexcept = 0;
    virtual void infoLongHold(Word jobKind) noexcept = 0;
    virtual void chargeHistory(Word revision, Word exclusiveBytes) noexcept = 0;
};

struct Metrics {
    Word live{}, oldestMs{}, exclusiveBytes{}, queued{}, queueBytes{}, untracked{};
};
struct Notice {
    Word revision, dirty;
    const void* summary;
};
struct Subscriber {
    virtual ~Subscriber() = default;
    virtual void record(Notice) noexcept = 0;
};
// One instance per supersession key. Consume once per tick on E.
struct Pending : Subscriber {
    Word revision{}, dirty{};
    bool ready{};
    void record(Notice n) noexcept override {
        ready = true;
        revision = n.revision;
        dirty |= n.dirty;
    }
    bool take(Word& latest, Word& regions) noexcept {
        if (!ready) return false;
        latest = revision;
        regions = std::exchange(dirty, 0);
        ready = false;
        return true;
    }
};

class Document;
struct Root;
struct Ticket;
struct Link {
    std::atomic<Link*> next{};
};
struct Work : Link {
    Word bytes{};
    virtual ~Work() = default;
    virtual void run() noexcept { delete this; }
};

class Handle {
    friend class Document;
    Root* root{};
    Ticket* ticket{};
    Handle(Root*, Word kind) noexcept;
public:
    Handle() = default;
    Handle(const Handle&) noexcept;
    Handle(Handle&&) noexcept;
    Handle& operator=(Handle) noexcept;
    ~Handle();
    explicit operator bool() const noexcept { return root != nullptr; }
    Word revision() const noexcept;
    const void* model() const noexcept;
    const void* derived() const noexcept;
    // Pass a pure result built from this snapshot. Racing callers may duplicate work.
    const void* install(Payload) const;
    Handle forJob(Word kind) const noexcept;
};

struct Reader {
    // Exclusive slot assigned by executor for the duration of acquire.
    std::size_t slot;
    Word kind;
    void (*checkpoint)(unsigned) noexcept = nullptr;
};

class Document {
    friend struct Root;
    friend class Handle;
    const std::thread::id editor = std::this_thread::get_id();
    Services& services;
    alignas(64) std::atomic<Root*> cell{};
    struct alignas(64) Hazard {
        std::atomic<Root*> pointer{};
        std::atomic_flag busy{};
        std::size_t hint{};
    };
    std::array<Hazard, 128> hazards{};
    std::unique_ptr<Ticket[]> tickets;
    const std::size_t capacity;
    std::vector<Subscriber*> subscribers;
    alignas(64) Link stub;
    std::atomic<Link*> tail{&stub};
    Link* head = &stub;
    std::atomic<Word> queued{}, bytes{}, since{};
    std::atomic<bool> raised{};
    std::atomic<Word> outstanding{}, overflow{};
    bool closed{}, delivering{};
    Word generation{};
    void requireEditor() const noexcept;
    void enqueue(Work*) noexcept;
    void link(Link*) noexcept;
    Work* pop() noexcept;
    Ticket* track(Root*, Word, std::size_t&) noexcept;
    template<class T> struct Node final : Work {
        Document& owner;
        T value;
        template<class... A> explicit Node(Document& d, A&&... args) : owner(d), value(std::forward<A>(args)...) { ++owner.outstanding; }
        ~Node() override { --owner.outstanding; }
    };
public:
    // Domain outlives jobs, handles, nodes and scheduled cleanup, including after close.
    explicit Document(Services&, std::size_t maxHandles = 16384);
    ~Document();
    void subscribe(Subscriber&);
    struct Commit {
        Word revision, exclusiveBytes;
        Payload model;
        Word dirty;
        const void* summary = nullptr;
        bool derivedProvenUnaffected = false;
    };
    // E only. Preparation allocates before the transaction's final publication.
    struct Draft {
        Root* value;
        explicit Draft(Root* p) : value(p) {}
        Draft(const Draft&) = delete;
        ~Draft();
    };
    Draft prepare(Commit);
    void publish(Draft&&) noexcept;
    void close() noexcept;
    Handle acquire(Reader) noexcept;
    void accountHistory(const Handle&) noexcept;
    // Serialized W callbacks (or explicit single-thread pump).
    void batch() noexcept;
    Metrics inspect();
    Word backlog() const noexcept { return queued.load(); }

    // Counted edges must form a DAG. Dropping a child enqueues one more item,
    // never descends recursively. Each destructor must do bounded local work.
    template<class T, class... A>
    std::shared_ptr<const T> makeNode(Word estimate, A&&... args) {
        auto* node = new Node<T>(*this, std::forward<A>(args)...);
        node->bytes = estimate;
        return {&node->value, [this, node](const T*) noexcept { enqueue(node); }};
    }
};

// SPEC-002-R-24. One editor-owned subscription per document and job key.
// The host supplies an increasing frame number and a bounded, nonblocking
// submitter. Only a successful submission transfers responsibility for work.
struct FrameTarget {
    virtual ~FrameTarget() = default;
    virtual bool submit(Handle snapshot, Word regions) noexcept = 0;
};

enum class FrameResult { idle, submitted, retry, closed };

class FrameSubscription final : public Subscriber {
    Document& document;
    Reader reader;
    FrameTarget& target;
    Pending pending;
    Word lastFrame{};
    bool started{};
    void record(Notice change) noexcept override { pending.record(change); }
public:
    FrameSubscription(Document& source, Reader slot, FrameTarget& sink)
        : document(source), reader(slot), target(sink) { document.subscribe(*this); }
    FrameSubscription(const FrameSubscription&) = delete;
    FrameSubscription& operator=(const FrameSubscription&) = delete;

    FrameResult frameTick(Word frame) noexcept {
        if (started && frame <= lastFrame) return FrameResult::idle;
        started = true;
        lastFrame = frame;
        Word revision{}, regions{};
        if (!pending.take(revision, regions)) return FrameResult::idle;
        auto snapshot = document.acquire(reader);
        if (!snapshot) return FrameResult::closed;
        if (target.submit(std::move(snapshot), regions)) return FrameResult::submitted;
        // The target may have triggered another notice during submission.
        // Preserve that newer revision and union both sets for the next tick.
        if (!pending.ready) pending.revision = revision;
        pending.dirty |= regions;
        pending.ready = true;
        return FrameResult::retry;
    }
};
} // namespace jubelle::snapshots
