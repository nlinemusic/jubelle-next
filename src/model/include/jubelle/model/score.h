// jubelle_model: the immutable score value (SPEC-001 section 5.2, 6.1, 6.2,
// 8.7).
//
// A Score is a value: every change (jubelle/model/primitive.h) returns a new
// Score and leaves the old one unchanged. Copying a Score is O(1) and shares
// all storage (persistent containers of jubelle_core with path copying,
// SPEC-001-R-183), so a copy is a snapshot that any thread may read without
// locks while the writer goes on producing new values (SPEC-001-R-182). A
// Score object itself is like a shared pointer: concurrent reads of one
// object are safe; assigning to it while another thread reads it is not.
//
// Contents (SPEC-001-R-006): the document identifier, the schema version, the
// ID allocator state, the metadata and project metadata, and the object table
// holding players, player groups, flows, drum kits, tunings and import
// records with everything they own. Layouts, style and engraving rules, the
// other libraries, playback settings, proofread dismissals and extension
// stores are later tasks' [confirm] (T-M01-06b boundary).
#pragma once

#include "jubelle/core/id.h"
#include "jubelle/core/persistent_map.h"
#include "jubelle/core/result.h"
#include "jubelle/model/organisation.h"
#include "jubelle/model/references.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace jubelle::model {

namespace detail {
struct ScoreAccess;
struct BarMapCache; // T-M01-15 (score_internal.h)

// T-M01-12 (SPEC-001-R-183, R-194; SPEC-002-R-25): one object of the
// table, stored once in its own immutable heap node and shared by every
// Score value, and every node of the object table, that holds it. The
// table's nodes therefore hold a pointer per object instead of the object
// itself, so path copying copies pointers (a superseded revision keeps only
// the copied table nodes and the objects that changed), and an object a
// change leaves equal can keep its node. The node is reference counted like
// the persistent containers' nodes (persistent_common.h) and counted in
// their statistics (SPEC-002-R-32). Copying, moving and destroying never
// fail; making a node may (std::bad_alloc, caught by the callers' guards).
//
// T-M01-13 (SPEC-001-R-190, SPEC-900 PB-113): per-kind storage. A node is a
// 24-byte header (count, ObjectData alternative index, slot, ID, parent)
// followed by the data of the object's own kind only, so each object takes
// the size of its kind rather than that of the largest kind. ObjectRef
// (organisation.h) reads it.
class StoredObject {
public:
    static StoredObject make(const Object& object);
    static StoredObject make(Object&& object);

    StoredObject(const StoredObject& other) noexcept : node_(other.node_) { node_->refs.retain(); }
    StoredObject(StoredObject&& other) noexcept : node_(other.node_) { other.node_ = nullptr; }
    StoredObject& operator=(const StoredObject& other) noexcept {
        StoredObject copy(other);
        std::swap(node_, copy.node_);
        return *this;
    }
    StoredObject& operator=(StoredObject&& other) noexcept {
        StoredObject moved(std::move(other));
        std::swap(node_, moved.node_);
        return *this;
    }
    ~StoredObject() {
        if (node_ != nullptr) {
            release();
        }
    }

    ObjectRef get() const noexcept {
        return ObjectRef(node_->id, node_->parent, node_->slot,
                         DataRef(node_->index, reinterpret_cast<const unsigned char*>(node_) + header_size));
    }
    // True when both hold the same node (then the objects are equal).
    bool same_node(const StoredObject& other) const noexcept { return node_ == other.node_; }
    friend bool operator==(const StoredObject& a, const StoredObject& b) {
        return a.node_ == b.node_ || a.get() == b.get();
    }

    // The bytes of the node holding an object of this data (statistics and
    // tests).
    static std::size_t node_bytes(const DataRef& data) noexcept;

private:
    struct Header {
        core::persistent_detail::RefCount refs;
        std::uint8_t index = 0; // the ObjectData alternative
        Slot slot = Slot::score_players;
        Id id;
        Id parent;
    };
    static constexpr std::size_t header_size = 24;
    static_assert(sizeof(Header) == header_size);
    explicit StoredObject(Header* node) noexcept : node_(node) {}
    template <class O>
    static StoredObject make_impl(O&& object);
    void release() noexcept;
    Header* node_;
};
} // namespace detail

// The Score's child lists: the six of T-M01-06b (players to import records)
// and, from T-M01-06e, swing feels, text styles, chord conventions,
// techniques and playback settings (root_slot_index, organisation.h).
inline constexpr std::size_t root_slot_count = 11;
// The number of all the Score's child lists, the layouts of T-M01-06f
// included (score_layouts, index 11). root_slot_count keeps its T-M01-06e
// value, because the tests of T-M01-06e check it.
inline constexpr std::size_t score_root_slot_count = 12;
// The number of all the Score's child lists, the seven root slots of
// T-M01-06g included (score_dismissals to score_articulation_playback,
// indices 12 to 18). score_root_slot_count keeps its T-M01-06f value,
// because the tests of T-M01-06f check it.
inline constexpr std::size_t jubelle_root_slot_count = 19;

class Score {
public:
    // Everything a Score stores, as plain values: what a file loader builds
    // before validation (SPEC-001-R-181 "on load"), and what tests use to
    // build damaged documents for the validator.
    struct Parts {
        DocumentId document_id;
        SchemaVersion schema = current_schema_version;
        core::IdAllocator allocator;
        ScoreMetadata metadata;
        ProjectMetadata project;
        // Child lists of the Score, indexed by root_slot_index(slot)
        // (Slot::score_players to Slot::score_import_records at their
        // enumeration values, then the T-M01-06e library slots, then the
        // T-M01-06f layouts).
        std::array<std::vector<Id>, jubelle_root_slot_count> root_children; // T-M01-06g
        std::vector<Object> objects; // any order
        // T-M01-06g: the last-resolved font records (SPEC-001-R-219), save
        // stamps, sorted by reference (font_record_less, jubelle.h).
        std::vector<FontRecord> font_records;
    };

    // A new, empty document with the given identifier (no players, no
    // flows). An identifier that is not a version-4 UUID is
    // model.E-PRECONDITION.
    // [confirm] SPEC-001 section 4 ("a score has one or more flows"): no
    // invariant requires a flow; a new empty document has none until the
    // New Score command (SPEC-02x) creates them.
    [[nodiscard]] static core::Result<Score> create(DocumentId document_id) noexcept;

    // Builds a Score from parts without checking invariants (run the
    // validator afterwards). Only what the representation cannot hold is
    // refused: two objects with the same ID are model.E-INVARIANT naming
    // SPEC-001-INV-001; object data failing check_object_values or metadata
    // failing check_metadata_values is model.E-PRECONDITION.
    [[nodiscard]] static core::Result<Score> from_parts(const Parts& parts) noexcept;

    // The parts of this Score, objects sorted by ID.
    [[nodiscard]] core::Result<Parts> to_parts() const noexcept;

    Score(const Score&) noexcept = default;
    Score(Score&&) noexcept = default;
    Score& operator=(const Score&) noexcept = default;
    Score& operator=(Score&&) noexcept = default;
    ~Score() = default;

    const DocumentId& document_id() const noexcept { return root_->document_id; }
    SchemaVersion schema_version() const noexcept { return root_->schema; }
    const core::IdAllocator& allocator() const noexcept { return allocator_; }
    const ScoreMetadata& metadata() const noexcept { return root_->metadata; }
    const ProjectMetadata& project() const noexcept { return root_->project; }
    // The last-resolved font records (SPEC-001-R-219): save stamps, set only
    // by apply_save_stamps. T-M01-06g.
    const std::vector<FontRecord>& font_records() const noexcept { return root_->font_records; }

    // The object with this ID, or an empty ObjectRef (== nullptr). T-M01-13:
    // a reference to the stored object (organisation.h), valid while this
    // Score value, or any copy sharing that object, lives.
    ObjectRef find(Id id) const noexcept {
        const detail::StoredObject* stored = objects_.find(id);
        return stored == nullptr ? ObjectRef() : stored->get();
    }
    std::size_t object_count() const noexcept { return objects_.size(); }

    // The child list of an owner's slot: owner = Id() for the Score's slots.
    // Empty if the owner does not exist or does not own that slot.
    std::span<const Id> children(Id owner, Slot slot) const noexcept;

    // Calls f(const ObjectRef&) for every object, in the deterministic order of
    // the object table (a function of the IDs alone, SPEC-002-R-116).
    template <class F>
    void for_each_object(F&& f) const {
        for (const auto& entry : objects_) {
            f(entry.second.get());
        }
    }

    // The derived reverse-reference index (SPEC-001-R-160): calls
    // f(Id referrer, std::uint32_t count) for every object holding a reference
    // to target (count = number of its reference fields or list entries that
    // name target). Runs in time proportional to the number of referrers.
    template <class F>
    void for_each_referrer(Id target, F&& f) const {
        if (const ReferrerSet* set = reverse_.find(target)) {
            for (const auto& entry : *set) {
                f(entry.first, entry.second);
            }
        }
    }
    std::size_t referrer_count(Id target) const noexcept {
        const ReferrerSet* set = reverse_.find(target);
        return set == nullptr ? 0 : set->size();
    }

    // Canonical equality (SPEC-001-R-208), including the allocator counter.
    friend bool operator==(const Score& a, const Score& b) noexcept;

private:
    friend struct detail::ScoreAccess;

    struct Root {
        DocumentId document_id;
        SchemaVersion schema = current_schema_version;
        ScoreMetadata metadata;
        ProjectMetadata project;
        std::array<std::vector<Id>, jubelle_root_slot_count> children; // T-M01-06g
        std::vector<FontRecord> font_records; // T-M01-06g: save stamps (R-219)
        friend bool operator==(const Root&, const Root&) = default;
    };
    using ReferrerSet = core::PersistentMap<Id, std::uint32_t>;
    using ReverseIndex = core::PersistentMap<Id, ReferrerSet>;

    Score() noexcept = default;

    std::shared_ptr<const Root> root_;
    core::PersistentMap<Id, detail::StoredObject> objects_; // T-M01-12: shared object nodes
    ReverseIndex reverse_;
    core::IdAllocator allocator_;
    // T-M01-15: the bar maps of the flows, derived data kept with the value
    // (SPEC-001-R-187: in memory only; never compared or saved), shared by
    // the copies and dropped for a flow when a change reaches its inputs.
    std::shared_ptr<const detail::BarMapCache> bar_maps_;
};

// What canonical equality compares besides the objects (SPEC-001-R-208).
enum class CompareAllocator : bool { no, yes };
enum class CompareSaveStamps : bool { no, yes };

// Canonical equality (SPEC-001-R-208): the same live objects with the same
// IDs, kinds, owners and child order, the same property values and
// references. The allocator counter is excluded for undo and redo
// (SPEC-001-R-172) and included for a failed transaction (R-179); save stamps
// are excluded from undo and redo equality (SPEC-001-R-007). Derived indexes
// are never compared.
bool canonically_equal(const Score& a, const Score& b, CompareAllocator allocator,
                       CompareSaveStamps stamps) noexcept;

// The save stamps (SPEC-001-R-007, R-008, R-217): set by a save outside the
// undo history; never by a primitive. Absent fields are left unchanged.
struct SaveStamps {
    std::optional<std::string> last_modified;  // ISO 8601
    std::optional<std::string> saved_by;       // application version
    std::optional<ProjectMetadata> project;    // refreshed from the project
    std::optional<DocumentId> new_document_id; // Save As, Duplicate
    // T-M01-06g (SPEC-001-R-219, SPEC-031-R-116): the font references the
    // document uses at this save, each with what it resolved to (face none
    // = missing). The stored records become exactly these references'; a
    // missing reference keeps its previous record unchanged if it has one
    // (refresh_font_records, jubelle/model/jubelle.h).
    std::optional<std::vector<FontRecord>> fonts;
};

// A Score equal to `score` except for the stamped values. An invalid date or
// document identifier, or (T-M01-06g) an invalid font record, is
// model.E-PRECONDITION.
[[nodiscard]] core::Result<Score> apply_save_stamps(const Score& score,
                                                    const SaveStamps& stamps) noexcept;

} // namespace jubelle::model
