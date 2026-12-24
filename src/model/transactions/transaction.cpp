#include "jubelle/model/transaction.h"
#include "jubelle/model/validate.h"
#include "../organisation/score_internal.h"
#include "remap_internal.h"

#include <algorithm>
#include <map>
#include <numeric>
#include <set>
#include <type_traits>

namespace jubelle::model {
using core::Result;
namespace {
using ErrorCode = core::ErrorCode;
using detail::IdRemap;

core::Error stale() noexcept {
    core::Error e(ErrorCode::model_stale);
    e.add_context(core::ContextKind::operation, "transaction.base");
    return e;
}
core::Error transaction_error(core::Error e, bool rebasing) noexcept {
    if (rebasing && (e.code() == ErrorCode::model_precondition ||
                     e.code() == ErrorCode::model_invariant ||
                     e.code() == ErrorCode::model_referenced)) {
        auto rejected = stale();
        for (const auto& frame : e.context()) {
            if (const auto* id = std::get_if<std::uint64_t>(&frame.value))
                rejected.add_context(frame.kind, *id);
        }
        return rejected;
    }
    return e;
}
Id mapped(Id id, const IdRemap& map) {
    const auto it = map.find(id);
    return it == map.end() ? id : it->second;
}
void remap_subtree(Subtree& tree, const IdRemap& map) {
    if (map.empty()) return;
    for (auto& o : tree) detail::remap_object(o, map);
}
Result<void> remap_property(const Score& working, Id target, Property property,
                             PropertyValue& value, const IdRemap& map) {
    if (!target.is_valid()) return {}; // root properties contain no object IDs
    const auto* original = working.find(target);
    if (!original) return core::fail(detail::precondition_at("remap target", target));
    Object temp = *original;
    if (!write_property(temp.data, property, value))
        return core::fail(detail::precondition_at("remap property", target));
    detail::remap_object(temp, map);
    JM_ASSIGN(value, detail::read_data_property(temp.data, property));
    return {};
}
Result<void> remap_primitive(Primitive& primitive, const Score& working, const IdRemap& map,
                              bool background) {
    return std::visit([&](auto& p) -> Result<void> {
        using P = std::remove_cvref_t<decltype(p)>;
        if constexpr (std::is_same_v<P, AllocateIdsPrimitive>) {
            if (background) return core::fail(detail::precondition("background allocation"));
        } else if constexpr (std::is_same_v<P, CreatePrimitive>) {
            if (background) {
                for (const auto& o : p.subtree)
                    if (!map.contains(o.id))
                        return core::fail(detail::precondition_at("background create", o.id));
            }
            p.parent = mapped(p.parent, map);
            remap_subtree(p.subtree, map);
        } else if constexpr (std::is_same_v<P, DeletePrimitive>) {
            p.id = mapped(p.id, map);
            p.parent = mapped(p.parent, map);
            remap_subtree(p.subtree, map);
        } else if constexpr (std::is_same_v<P, MovePrimitive>) {
            p.id = mapped(p.id, map);
            p.old_parent = mapped(p.old_parent, map);
            p.new_parent = mapped(p.new_parent, map);
        } else if constexpr (std::is_same_v<P, SetPrimitive>) {
            p.id = mapped(p.id, map);
            if (!map.empty()) {
                if (static_cast<std::size_t>(p.property) >= jubelle_property_count)
                    return core::fail(detail::precondition("remap property id"));
                JM_TRY(remap_property(working, p.id, p.property, p.old_value, map));
                JM_TRY(remap_property(working, p.id, p.property, p.new_value, map));
            }
        } else if constexpr (std::is_same_v<P, ReplaceItemsPrimitive>) {
            if (background) {
                std::set<Id> old_ids;
                for (const auto& sub : p.old_items)
                    for (const auto& o : sub) old_ids.insert(o.id);
                for (const auto& sub : p.new_items)
                    for (const auto& o : sub)
                        if (!old_ids.contains(o.id) && !map.contains(o.id))
                            return core::fail(detail::precondition_at("background replace", o.id));
            }
            p.voice = mapped(p.voice, map);
            for (auto& sub : p.old_items) remap_subtree(sub, map);
            for (auto& sub : p.new_items) remap_subtree(sub, map);
        }
        return {};
    }, primitive);
}

// The public transaction path may create only IDs allocated by this
// transaction. Otherwise a deleted ID could be resurrected by an ordinary
// request. History replay is the intentional R-156 exception.
Result<void> check_fresh(const Primitive& primitive, std::uint64_t first,
                         std::uint64_t next, std::set<Id>& created) {
    auto check = [&](Id id) -> Result<void> {
        if (id.value() < first || id.value() >= next || !created.insert(id).second)
            return core::fail(detail::precondition_at("transaction: new ID not fresh", id));
        return {};
    };
    if (const auto* create = std::get_if<CreatePrimitive>(&primitive)) {
        for (const auto& o : create->subtree) JM_TRY(check(o.id));
    } else if (const auto* replace = std::get_if<ReplaceItemsPrimitive>(&primitive)) {
        std::set<Id> old;
        for (const auto& sub : replace->old_items)
            for (const auto& o : sub) old.insert(o.id);
        for (const auto& sub : replace->new_items)
            for (const auto& o : sub)
                if (!old.contains(o.id)) JM_TRY(check(o.id));
    }
    return {};
}

struct Touched {
    std::map<Id, bool> ids;
    void add(Id id, bool ownership = false) { ids[id] |= ownership; }
    void subtree(const Subtree& objects) {
        for (const auto& o : objects) { add(o.id, true); add(o.parent, true); }
    }
    void primitive(const Primitive& primitive) {
        std::visit([&](const auto& p) {
            using P = std::remove_cvref_t<decltype(p)>;
            if constexpr (std::is_same_v<P, CreatePrimitive> ||
                          std::is_same_v<P, DeletePrimitive>) {
                add(p.parent, true);
                subtree(p.subtree);
            } else if constexpr (std::is_same_v<P, SetPrimitive>) {
                add(p.id);
            } else if constexpr (std::is_same_v<P, MovePrimitive>) {
                add(p.id, true);
                add(p.old_parent, true);
                add(p.new_parent, true);
            } else if constexpr (std::is_same_v<P, ReplaceItemsPrimitive>) {
                add(p.voice, true);
                for (const auto& sub : p.old_items) subtree(sub);
                for (const auto& sub : p.new_items) subtree(sub);
            }
        }, primitive);
    }
};

void all_regions(const Score& score, bool before, std::vector<MusicRegion>& out) {
    for (Id flow : score.children(Id(), Slot::score_flows)) {
        const auto bars = score.children(flow, Slot::flow_bars);
        if (!bars.empty()) out.push_back({flow, bars.front(), bars.back(), before, true});
    }
}
Result<ChangeSummary> summarize(const Score& before, const Score& after, const Touched& touched) {
    ChangeSummary summary;
    bool music = false;
    for (const auto& [id, ownership] : touched.ids) {
        const Object* left = before.find(id);
        const Object* right = after.find(id);
        ObjectChange entry{id, ChangeKind::modified, {}, ownership};
        if (id.is_valid()) {
            if (!left && !right) continue;
            if (!left) entry.kind = ChangeKind::created;
            else if (!right) entry.kind = ChangeKind::deleted;
            else if (*left == *right) continue;
            music = true;
        } else {
            summary.metadata = before.metadata() != after.metadata() ||
                               before.project() != after.project() ||
                               before.font_records() != after.font_records() ||
                               before.document_id() != after.document_id();
            bool root_children_changed = false;
            if (ownership) {
                // Parent slots modified by create/delete/move can cancel out.
                for (std::size_t i = 0; i < jubelle_root_slot_count; ++i) {
                    const auto& a = detail::ScoreAccess::root(before).children[i];
                    const auto& b = detail::ScoreAccess::root(after).children[i];
                    root_children_changed |= a != b;
                }
            }
            entry.ownership_or_children = root_children_changed;
            if (!summary.metadata && !root_children_changed) continue;
        }
        if (entry.kind == ChangeKind::modified) {
            for (std::size_t i = 0; i < jubelle_property_count; ++i) {
                const auto property = static_cast<Property>(i);
                const auto& info = property_info(property);
                if (id.is_valid() ? (info.on_root ||
                    (info.owner != left->kind() && info.owner != right->kind())) :
                    !info.on_root) continue;
                if (id.is_valid() && left->kind() != right->kind()) {
                    // A replace can change the variant/kind of a surviving ID.
                    entry.properties.push_back(property);
                    continue;
                }
                auto a = get_property(before, id, property);
                auto b = get_property(after, id, property);
                if (!a && a.error().code() != ErrorCode::model_precondition)
                    return core::fail(a.error());
                if (!b && b.error().code() != ErrorCode::model_precondition)
                    return core::fail(b.error());
                if (static_cast<bool>(a) != static_cast<bool>(b) || (a && b && *a != *b))
                    entry.properties.push_back(property);
            }
        }
        summary.objects.push_back(std::move(entry));
    }
    // SPEC-001-R-178 permits over-approximation. Until the per-family
    // dependency map exists, no music/layout/playback consumer can be
    // under-invalidated: include complete old and new flow ranges.
    if (music) {
        all_regions(before, true, summary.music);
        all_regions(after, false, summary.music);
        summary.bar_map = summary.meter = summary.key = summary.tempo = true;
        summary.swing = summary.structure = summary.music_level = true;
        summary.playback = summary.library = summary.style_level = true;
    }
    summary.all_layouts = music || summary.metadata;
    return summary;
}

[[maybe_unused]] bool only_metadata_or_allocation(const std::vector<Primitive>& steps) {
    return std::all_of(steps.begin(), steps.end(), [](const Primitive& primitive) {
        if (std::holds_alternative<AllocateIdsPrimitive>(primitive)) return true;
        const auto* set = std::get_if<SetPrimitive>(&primitive);
        return set && !set->id.is_valid();
    });
}
// SPEC-001-R-180. The previous revision passed validation. Exactly one
// successfully applied note_pitch Set preserves ownership, references,
// pitch kind (including spanner/attachment restrictions) and timing.
// Prove the remaining pitch invariants from the resulting score. Any
// uncertainty goes to the full checker, including for its diagnostics.
[[maybe_unused]] bool valid_isolated_pitch(const Score& score,
                                           const std::vector<Primitive>& steps) {
    if (steps.size() != 1) return false;
    const auto* set = std::get_if<SetPrimitive>(&steps.front());
    if (!set || set->property != Property::note_pitch) return false;
    const auto* object = score.find(set->id);
    const auto* note = object ? std::get_if<NoteData>(&object->data) : nullptr;
    if (!note || note->kind != PitchKind::pitched || note->written_override ||
        note->string_index || note->tie_target.is_valid()) return false;

    // INV-009, INV-025. No written spelling or string to reconcile.
    const auto alteration = note->pitch.alteration();
    if (alteration.den() <= 0 || std::gcd(alteration.num(), alteration.den()) != 1 ||
        !concert_pitch_in_range(note->pitch)) return false;

    // INV-018. No sibling can collide with the new spelling.
    const auto* parent = score.find(object->parent);
    const auto* event = parent ? std::get_if<EventData>(&parent->data) : nullptr;
    if (!event || event->notes.size() != 1 || event->notes.front() != object->id)
        return false;

    // INV-026. The source note owns a tie, so inspecting the target's
    // flags alone cannot rule out a tie ending here.
    bool incoming = false;
    score.for_each_referrer(object->id, [&](Id id, std::uint32_t) {
        const auto* source = score.find(id);
        const auto* other = source ? std::get_if<NoteData>(&source->data) : nullptr;
        if (!source || (other && other->tie_target == object->id)) incoming = true;
    });
    return !incoming;
}

Result<void> validate_transaction(const Score& score, const std::vector<Primitive>& steps) {
    // Metadata and allocator edits cannot affect object invariants; each
    // primitive already checks its value/counter. General edits use the full
    // validator until all registered checkers accept a touched-region input.
    // [confirm] SPEC-001-R-180: general incremental validation remains open.
#if defined(JUBELLE_CHECK_LEVEL) && JUBELLE_CHECK_LEVEL >= 2
    (void)steps;
    return validate_document(score);
#else
    if (valid_isolated_pitch(score, steps)) return {};
    if (only_metadata_or_allocation(steps))
        return check_metadata_values(score.metadata(), score.project());
    return validate_document(score);
#endif
}
} // namespace

ChangeQueue::ChangeQueue() : head_(new Node), tail_(head_) {}
ChangeQueue::~ChangeQueue() {
    for (auto* node = head_; node;) {
        auto* next = node->next.load(std::memory_order_relaxed);
        delete node;
        node = next;
    }
}
void ChangeQueue::push(std::unique_ptr<Node> node) noexcept {
    auto* next = node.release();
    tail_->next.store(next, std::memory_order_release);
    tail_ = next;
}
Snapshot ChangeQueue::take() noexcept {
    auto* next = head_->next.load(std::memory_order_acquire);
    if (!next) return {};
    auto* old = std::exchange(head_, next);
    auto out = std::move(next->snapshot);
    delete old;
    return out;
}

ModelDocument::ModelDocument(Score score, snapshots::Services& services)
    : writer_(std::this_thread::get_id()), publication_(services), current_(std::move(score)) {}
Result<std::unique_ptr<ModelDocument>> ModelDocument::create(
    Score score, snapshots::Services& services) noexcept {
    return detail::guarded<Result<std::unique_ptr<ModelDocument>>>("document.create", [&]() -> Result<std::unique_ptr<ModelDocument>> {
        JM_TRY(validate_document(score));
        auto doc = std::unique_ptr<ModelDocument>(new ModelDocument(std::move(score), services));
        auto payload = std::make_shared<const Revision>(Revision{0, doc->current_, {}});
        auto draft = doc->publication_.prepare({0, sizeof(Revision), payload, 0});
        doc->publication_.publish(std::move(draft));
        return Result<std::unique_ptr<ModelDocument>>(std::move(doc));
    });
}
bool ModelDocument::on_writer() const noexcept { return writer_ == std::this_thread::get_id(); }
ModelDocument::~ModelDocument() {
    if (!closed_) close();
    // The runtime domain must outlive all snapshots and scheduled callbacks.
    while (publication_.backlog()) publication_.batch();
}
void ModelDocument::close() noexcept {
    if (!on_writer() || applying_) core::detail::contract_failure("document.close context");
    if (!closed_) {
        closed_ = true;
        publication_.close();
    }
}
Snapshot ModelDocument::acquire(snapshots::Reader reader) noexcept {
    if (reader.slot >= 127) return {};
    return Snapshot(publication_.acquire(reader));
}
Result<std::shared_ptr<ChangeQueue>> ModelDocument::subscribe() noexcept {
    if (!on_writer() || closed_ || applying_)
        return core::fail(detail::precondition("document.subscribe context"));
    return detail::guarded<Result<std::shared_ptr<ChangeQueue>>>("document.subscribe", [&] {
        auto queue = std::make_shared<ChangeQueue>();
        queues_.push_back(queue);
        return Result<std::shared_ptr<ChangeQueue>>(std::move(queue));
    });
}
Result<std::shared_ptr<const ChangeSet>> ModelDocument::prepare_and_publish(
    Score score, ChangeSet change) noexcept {
    return detail::guarded<Result<std::shared_ptr<const ChangeSet>>>("document.publish", [&] {
        auto record = std::make_shared<const ChangeSet>(std::move(change));
        auto payload = std::make_shared<const Revision>(Revision{record->after, score, record});
        // Allocate every notification before committing. Queue insertion and
        // snapshot acquisition below are non-allocating.
        using Pending = std::pair<std::shared_ptr<ChangeQueue>, std::unique_ptr<ChangeQueue::Node>>;
        std::vector<Pending> pending;
        for (auto it = queues_.begin(); it != queues_.end();) {
            if (auto queue = it->lock()) {
                pending.emplace_back(std::move(queue), std::make_unique<ChangeQueue::Node>());
                ++it;
            } else it = queues_.erase(it);
        }
        // [confirm] SPEC-002-R-31: this is a lower-bound bookkeeping size,
        // not measured exclusive memory of persistent model nodes.
        auto draft = publication_.prepare({record->after, sizeof(Revision) + sizeof(ChangeSet),
                                           payload, record->summary.all_layouts ? 1U : 0U,
                                           &record->summary});
        current_ = std::move(score);
        revision_ = record->after;
        publication_.publish(std::move(draft));
        if (!pending.empty()) {
            const auto pin = publication_.acquire({127, 0});
            for (auto& [queue, node] : pending) {
                node->snapshot = Snapshot(pin);
                queue->push(std::move(node));
            }
        }
        return Result<std::shared_ptr<const ChangeSet>>(std::move(record));
    });
}
Result<std::shared_ptr<const ChangeSet>> ModelDocument::submit(TransactionRequest request) noexcept {
    return submit_impl(std::move(request), false);
}
Result<std::shared_ptr<const ChangeSet>> ModelDocument::submit_impl(
    TransactionRequest request, bool history_replay) noexcept {
    if (!on_writer() || closed_ || applying_)
        return core::fail(detail::precondition("transaction.writer"));
    if (request.base > revision_ || (request.base != revision_ && !request.rebasable))
        return core::fail(stale());
    if (revision_ == std::numeric_limits<RevisionNumber>::max())
        return core::fail(detail::overflow("transaction.revision"));
    applying_ = true;
    struct Reset { bool& flag; ~Reset() { flag = false; } } reset{applying_};
    return detail::guarded<Result<std::shared_ptr<const ChangeSet>>>("transaction.submit", [&]()
        -> Result<std::shared_ptr<const ChangeSet>> {
        const bool rebasing = request.base != revision_;
        if (!request.from_background && request.provisional_count)
            return core::fail(detail::precondition("foreground provisional IDs"));
        Score working = current_;
        std::vector<Primitive> applied;
        IdRemap map;
        if (request.provisional_count) {
            const auto next = working.allocator().next_value();
            const auto count = request.provisional_count;
            // Do not let local tokens collide with an existing or newly
            // allocated ID, even near the allocator's exhaustion boundary.
            if (count > (std::numeric_limits<std::uint64_t>::max() - next) / 2)
                return core::fail(detail::overflow("transaction.local IDs"));
            const auto first = next;
            const Primitive allocate = AllocateIdsPrimitive{count};
            JM_ASSIGN(working, apply_primitive(working, allocate));
            applied.push_back(allocate);
            for (std::uint64_t i = 0; i < count; ++i)
                map.emplace(provisional_id(i), Id::from_value(first + i));
        }
        Touched touched;
        std::set<Id> fresh;
        const auto first_new_id = current_.allocator().next_value();
        for (auto& primitive : request.primitives) {
            if (rebasing && std::holds_alternative<AllocateIdsPrimitive>(primitive))
                return core::fail(stale());
            auto remap = remap_primitive(primitive, working, map, request.from_background);
            if (!remap) return core::fail(transaction_error(remap.error(), rebasing));
            if (!history_replay) {
                auto check = check_fresh(primitive, first_new_id, working.allocator().next_value(), fresh);
                if (!check) return core::fail(transaction_error(check.error(), rebasing));
            }
            auto next = apply_primitive(working, primitive);
            if (!next) return core::fail(transaction_error(next.error(), rebasing));
            touched.primitive(primitive);
            working = std::move(next).value();
            applied.push_back(std::move(primitive));
        }
        const auto valid = validate_transaction(working, applied);
        if (!valid) return core::fail(transaction_error(valid.error(), rebasing));
        ChangeSummary summary;
        JM_ASSIGN(summary, summarize(current_, working, touched));
        const bool undoable = !summary.objects.empty();
        // An allocation-only transaction advances the revision and allocator,
        // but never creates an undo step. Replay itself is a new change set.
        ChangeSet record{current_.document_id(), revision_, revision_ + 1, std::move(request.label),
                         std::move(applied), std::move(summary), undoable};
        return prepare_and_publish(std::move(working), std::move(record));
    });
}

Result<std::shared_ptr<const ChangeSet>> ModelDocument::undo(const ChangeSet& change) noexcept {
    if (!on_writer() || closed_ || applying_ || !change.undoable ||
        change.document != current_.document_id())
        return core::fail(detail::precondition("transaction.undo"));
    return detail::guarded<Result<std::shared_ptr<const ChangeSet>>>("transaction.undo", [&]()
        -> Result<std::shared_ptr<const ChangeSet>> {
        TransactionRequest request{revision_, false, false, 0, change.label, {}};
        for (auto it = change.primitives.rbegin(); it != change.primitives.rend(); ++it) {
            std::optional<Primitive> step;
            JM_ASSIGN(step, inverse(*it));
            if (step) request.primitives.push_back(std::move(*step));
        }
        return submit_impl(std::move(request), true);
    });
}
Result<std::shared_ptr<const ChangeSet>> ModelDocument::redo(const ChangeSet& change) noexcept {
    if (!on_writer() || closed_ || applying_ || !change.undoable ||
        change.document != current_.document_id())
        return core::fail(detail::precondition("transaction.redo"));
    return detail::guarded<Result<std::shared_ptr<const ChangeSet>>>("transaction.redo", [&]()
        -> Result<std::shared_ptr<const ChangeSet>> {
        TransactionRequest request{revision_, false, false, 0, change.label, {}};
        for (const auto& step : change.primitives)
            if (!std::holds_alternative<AllocateIdsPrimitive>(step)) request.primitives.push_back(step);
        return submit_impl(std::move(request), true);
    });
}
Result<std::shared_ptr<const ChangeSet>> ModelDocument::save(const SaveStamps& stamps) noexcept {
    if (!on_writer() || closed_ || applying_)
        return core::fail(detail::precondition("transaction.save"));
    if (revision_ == std::numeric_limits<RevisionNumber>::max())
        return core::fail(detail::overflow("transaction.revision"));
    applying_ = true;
    struct Reset { bool& flag; ~Reset() { flag = false; } } reset{applying_};
    return detail::guarded<Result<std::shared_ptr<const ChangeSet>>>("transaction.save", [&]()
        -> Result<std::shared_ptr<const ChangeSet>> {
        Score stamped = current_;
        JM_ASSIGN(stamped, apply_save_stamps(current_, stamps));
        JM_TRY(validate_document(stamped));
        ChangeSummary summary;
        summary.metadata = summary.all_layouts = true;
        summary.objects.push_back({Id(), ChangeKind::modified, {}, false});
        return prepare_and_publish(std::move(stamped),
            {current_.document_id(), revision_, revision_ + 1, "Save", {}, std::move(summary), false});
    });
}
} // namespace jubelle::model
