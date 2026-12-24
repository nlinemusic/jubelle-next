// Document transactions and typed snapshots (SPEC-001 sections 8.2, 8.4, 8.7).
// Transaction requests are values and can be prepared away from the writer.
#pragma once

#include "jubelle/model/primitive.h"
#include "jubelle/model/validate.h"
#include "snapshots.h"

#include <limits>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace jubelle::model {

using RevisionNumber = std::uint64_t;
struct TransactionRequest {
    RevisionNumber base{};
    bool rebasable{};
    bool from_background{};
    // ID tokens from the top of the ID range, distinct from allocated IDs.
    // The writer maps 0..provisional_count-1 to consecutive fresh IDs.
    std::uint64_t provisional_count{};
    std::string label;
    std::vector<Primitive> primitives;
};

inline constexpr Id provisional_id(std::uint64_t index) noexcept {
    return Id::from_value(std::numeric_limits<std::uint64_t>::max() - index);
}

enum class ChangeKind { created, deleted, modified };
struct ObjectChange {
    Id id; // none = document root
    ChangeKind kind{};
    std::vector<Property> properties;
    bool ownership_or_children{};
};
struct MusicRegion {
    Id flow;
    Id first_bar;
    Id last_bar;
    bool before_revision{}; // also covers deleted/reordered bars
    bool all_staves{true};
};
struct ChangeSummary {
    std::vector<ObjectChange> objects;
    std::vector<MusicRegion> music;
    bool bar_map{}, meter{}, key{}, tempo{}, swing{}, structure{};
    bool all_layouts{}, music_level{}, layout_only{}, style_level{};
    bool playback{}, metadata{}, library{};
};
struct ChangeSet {
    DocumentId document;
    RevisionNumber before{}, after{};
    std::string label;
    std::vector<Primitive> primitives;
    ChangeSummary summary;
    bool undoable{};
};

// Published revisions share the underlying Score's immutable persistent nodes.
struct Revision {
    RevisionNumber number;
    Score score;
    std::shared_ptr<const ChangeSet> change;
};

class Snapshot {
public:
    Snapshot() = default;
    explicit operator bool() const noexcept { return static_cast<bool>(handle_); }
    const Revision& get() const noexcept { return *static_cast<const Revision*>(handle_.model()); }
    const Revision* operator->() const noexcept { return &get(); }
private:
    friend class ModelDocument;
    explicit Snapshot(snapshots::Handle handle) noexcept : handle_(std::move(handle)) {}
    snapshots::Handle handle_;
};

// One ordered queue per subscriber. The producer only allocates before
// publication and enqueues a snapshot; the consumer runs on its own context.
// Exactly one consumer per queue, which must be released before the document
// domain is destroyed (same lifetime rule as the runtime snapshot handles).
class ChangeQueue {
    friend class ModelDocument;
    struct Node {
        std::atomic<Node*> next{};
        Snapshot snapshot;
    };
    Node* head_;
    Node* tail_;
    void push(std::unique_ptr<Node> node) noexcept;
public:
    ChangeQueue();
    ~ChangeQueue();
    ChangeQueue(const ChangeQueue&) = delete;
    ChangeQueue& operator=(const ChangeQueue&) = delete;
    Snapshot take() noexcept;
};

class ModelDocument {
public:
    // Begin with an invariant-valid score. The writer is the creating thread.
    static core::Result<std::unique_ptr<ModelDocument>>
    create(Score score, snapshots::Services& services) noexcept;
    ~ModelDocument();
    ModelDocument(const ModelDocument&) = delete;
    ModelDocument& operator=(const ModelDocument&) = delete;

    // Slots 0..126 belong to external snapshot readers; 127 to the writer.
    Snapshot acquire(snapshots::Reader reader) noexcept;
    core::Result<std::shared_ptr<ChangeQueue>> subscribe() noexcept;

    // The writer checks request preconditions and validates before publishing.
    // A failed transaction never advances the revision or allocator.
    core::Result<std::shared_ptr<const ChangeSet>> submit(TransactionRequest request) noexcept;
    core::Result<std::shared_ptr<const ChangeSet>> undo(const ChangeSet& change) noexcept;
    core::Result<std::shared_ptr<const ChangeSet>> redo(const ChangeSet& change) noexcept;
    core::Result<std::shared_ptr<const ChangeSet>> save(const SaveStamps& stamps) noexcept;

    // Shutdown on the writer, then drain reclamation on the serialized worker
    // (or explicitly in single-thread mode). Release readers/queues first.
    void close() noexcept;
    void collect() noexcept { publication_.batch(); }
    std::uint64_t backlog() const noexcept { return publication_.backlog(); }
private:
    explicit ModelDocument(Score score, snapshots::Services& services);
    bool on_writer() const noexcept;
    core::Result<std::shared_ptr<const ChangeSet>>
    prepare_and_publish(Score score, ChangeSet change) noexcept;
    core::Result<std::shared_ptr<const ChangeSet>>
    submit_impl(TransactionRequest request, bool history_replay) noexcept;
    std::thread::id writer_;
    snapshots::Document publication_;
    Score current_;
    // T-M02-04: derived data of the incremental validator (validate.h),
    // valid for current_.
    IncrementalCache cache_;
    RevisionNumber revision_{};
    bool closed_{};
    bool applying_{};
    std::vector<std::weak_ptr<ChangeQueue>> queues_;
};

} // namespace jubelle::model
