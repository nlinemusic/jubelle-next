// jubelle_model: the immutable score value (SPEC-001 sections 5.2, 6.1, 6.2,
// 8.7) and canonical equality (SPEC-001-R-208).
#include "jubelle/model/score.h"

#include "score_internal.h"
#include "../jubelle/jubelle_internal.h"

#include <algorithm>
#include <map>

namespace jubelle::model {

using core::Result;
using detail::ScoreAccess;
using detail::StoredObject;

namespace {

std::size_t root_index(Slot slot) noexcept {
    return root_slot_index(slot); // T-M01-06e: the library slots follow the first six
}

// The references of an object, counted per target, sorted by target.
std::vector<std::pair<Id, std::uint32_t>> counted_refs(const DataRef& data) {
    std::vector<OutgoingRef> refs = references_of(data);
    std::sort(refs.begin(), refs.end(),
              [](const OutgoingRef& a, const OutgoingRef& b) { return a.target < b.target; });
    std::vector<std::pair<Id, std::uint32_t>> out;
    for (const OutgoingRef& r : refs) {
        if (!out.empty() && out.back().first == r.target) {
            ++out.back().second;
        } else {
            out.emplace_back(r.target, 1u);
        }
    }
    return out;
}

Result<void> adjust_referrer(ScoreAccess::ReverseIndex& index, Id target, Id referrer,
                             std::int64_t delta) noexcept {
    const ScoreAccess::ReferrerSet* existing = index.find(target);
    ScoreAccess::ReferrerSet set = existing ? *existing : ScoreAccess::ReferrerSet();
    const std::uint32_t* count = set.find(referrer);
    const std::int64_t now = (count ? static_cast<std::int64_t>(*count) : 0) + delta;
    if (now < 0) {
        core::detail::contract_failure("reverse index count below zero");
    }
    if (now == 0) {
        JM_ASSIGN(set, set.erase(referrer));
    } else {
        JM_ASSIGN(set, set.set(referrer, static_cast<std::uint32_t>(now)));
    }
    if (set.empty()) {
        JM_ASSIGN(index, index.erase(target));
    } else {
        JM_ASSIGN(index, index.set(target, set));
    }
    return {};
}

bool roots_equal(const ScoreAccess::Root& a, const ScoreAccess::Root& b,
                 CompareSaveStamps stamps) noexcept {
    if (stamps == CompareSaveStamps::yes) {
        return a == b;
    }
    // Save stamps (SPEC-001-R-007, R-008, R-217): the last-modified date, the
    // version that last saved, the project metadata refreshed at save, and
    // the document identifier.
    ScoreMetadata ma = a.metadata;
    ScoreMetadata mb = b.metadata;
    ma.last_modified.reset();
    mb.last_modified.reset();
    ma.saved_by.reset();
    mb.saved_by.reset();
    return a.schema == b.schema && ma == mb && a.children == b.children;
}

} // namespace

// --- StoredObject (T-M01-12) ----------------------------------------------------

namespace detail {

namespace {
// Every alternative fits after the 24-byte header without padding.
template <std::size_t... I>
constexpr bool alignments_fit(std::index_sequence<I...>) {
    return ((alignof(std::variant_alternative_t<I, ObjectData>) <= 8) && ...);
}
static_assert(alignments_fit(std::make_index_sequence<std::variant_size_v<ObjectData>>{}));

// The size of each alternative, and its destructor, by alternative index.
template <std::size_t... I>
constexpr std::array<std::size_t, sizeof...(I)> data_sizes(std::index_sequence<I...>) {
    return {sizeof(std::variant_alternative_t<I, ObjectData>)...};
}
constexpr auto sizes = data_sizes(std::make_index_sequence<std::variant_size_v<ObjectData>>{});

using Destroy = void (*)(void*) noexcept;
template <std::size_t... I>
constexpr std::array<Destroy, sizeof...(I)> data_destructors(std::index_sequence<I...>) {
    return {[](void* p) noexcept {
        using T = std::variant_alternative_t<I, ObjectData>;
        static_cast<T*>(p)->~T();
    }...};
}
constexpr auto destructors =
    data_destructors(std::make_index_sequence<std::variant_size_v<ObjectData>>{});
} // namespace

std::size_t StoredObject::node_bytes(const DataRef& data) noexcept {
    return header_size + sizes[data.index()];
}

template <class O>
StoredObject StoredObject::make_impl(O&& object) {
    const std::size_t index = object.data.index();
    const std::size_t bytes = header_size + sizes[index];
    void* p = core::persistent_detail::allocate_node(bytes);
    try {
        auto* h = ::new (p) Header();
        h->index = static_cast<std::uint8_t>(index);
        h->slot = object.slot;
        h->id = object.id;
        h->parent = object.parent;
        void* payload = static_cast<unsigned char*>(p) + header_size;
        visit_data(
            [payload](auto&& x) {
                using T = std::remove_cvref_t<decltype(x)>;
                ::new (payload) T(std::forward<decltype(x)>(x));
            },
            std::forward<O>(object).data);
        return StoredObject(h);
    } catch (...) {
        core::persistent_detail::free_node(p, bytes);
        throw;
    }
}

StoredObject StoredObject::make(const Object& object) { return make_impl(object); }

StoredObject StoredObject::make(Object&& object) { return make_impl(std::move(object)); }

void StoredObject::release() noexcept {
    if (node_->refs.release()) {
        const std::size_t index = node_->index;
        destructors[index](reinterpret_cast<unsigned char*>(node_) + header_size);
        node_->~Header();
        core::persistent_detail::free_node(node_, header_size + sizes[index]);
    }
}

} // namespace detail

// --- ScoreAccess ----------------------------------------------------------------

Result<void> ScoreAccess::add_referrer(ReverseIndex& index, Id target, Id referrer,
                                       std::uint32_t count) noexcept {
    return adjust_referrer(index, target, referrer, count);
}

Result<void> ScoreAccess::put(Score& s, const Object& object) noexcept {
    return detail::guarded<Result<void>>("score.put", [&]() -> Result<void> {
        std::vector<std::pair<Id, std::uint32_t>> before;
        ObjectRef old = s.find(object.id);
        if (old) {
            before = counted_refs(old->data);
        }
        // T-M01-15: the kept bar maps built from this object.
        if (s.bar_maps_ && (bar_map_input(object.kind()) || (old && bar_map_input(old->kind())))) {
            forget_bar_maps(s, object.id);
        }
        const std::vector<std::pair<Id, std::uint32_t>> after = counted_refs(object.data);
        ReverseIndex index = s.reverse_;
        // Merge the two sorted lists and apply the differences.
        std::size_t i = 0;
        std::size_t j = 0;
        while (i < before.size() || j < after.size()) {
            if (j == after.size() || (i < before.size() && before[i].first < after[j].first)) {
                JM_TRY(adjust_referrer(index, before[i].first, object.id,
                                       -static_cast<std::int64_t>(before[i].second)));
                ++i;
            } else if (i == before.size() || after[j].first < before[i].first) {
                JM_TRY(adjust_referrer(index, after[j].first, object.id, after[j].second));
                ++j;
            } else {
                const std::int64_t delta = static_cast<std::int64_t>(after[j].second) -
                                           static_cast<std::int64_t>(before[i].second);
                if (delta != 0) {
                    JM_TRY(adjust_referrer(index, after[j].first, object.id, delta));
                }
                ++i;
                ++j;
            }
        }
        JM_ASSIGN(s.objects_, s.objects_.set(object.id, StoredObject::make(object)));
        s.reverse_ = std::move(index);
        return {};
    });
}

Result<void> ScoreAccess::erase(Score& s, Id id) noexcept {
    return detail::guarded<Result<void>>("score.erase", [&]() -> Result<void> {
        ObjectRef old = s.find(id);
        if (old == nullptr) {
            return core::fail(detail::precondition_at("score.erase", id));
        }
        if (s.bar_maps_ && bar_map_input(old->kind())) {
            forget_bar_maps(s, id); // T-M01-15
        }
        ReverseIndex index = s.reverse_;
        for (const auto& [target, count] : counted_refs(old->data)) {
            JM_TRY(adjust_referrer(index, target, id, -static_cast<std::int64_t>(count)));
        }
        JM_ASSIGN(s.objects_, s.objects_.erase(id));
        s.reverse_ = std::move(index);
        return {};
    });
}

Result<ScoreAccess::ReverseIndex> ScoreAccess::recompute_reverse(const Score& s) noexcept {
    return detail::guarded<Result<ReverseIndex>>(
        "score.recompute_reverse", [&]() -> Result<ReverseIndex> {
            // Collect deterministically (std::map by target, then referrer), then
            // build the persistent index.
            std::map<Id, std::map<Id, std::uint32_t>> all;
            for (const auto& entry : s.objects_) {
                for (const auto& [target, count] : counted_refs(entry.second.get().data)) {
                    all[target][entry.first] += count;
                }
            }
            ReverseIndex index;
            for (const auto& [target, referrers] : all) {
                ReferrerSet set;
                for (const auto& [referrer, count] : referrers) {
                    JM_ASSIGN(set, set.set(referrer, count));
                }
                JM_ASSIGN(index, index.set(target, set));
            }
            return index;
        });
}

// --- Score ------------------------------------------------------------------------

Result<Score> Score::create(DocumentId document_id) noexcept {
    if (!document_id.is_valid()) {
        return core::fail(detail::precondition("score.create document identifier"));
    }
    return detail::guarded<Result<Score>>("score.create", [&]() -> Result<Score> {
        Score s;
        auto root = std::make_shared<Root>();
        root->document_id = document_id;
        root->schema = current_schema_version;
        s.root_ = std::move(root);
        return s;
    });
}

Result<Score> Score::from_parts(const Parts& parts) noexcept {
    JM_TRY(check_metadata_values(parts.metadata, parts.project));
    return detail::guarded<Result<Score>>("score.from_parts", [&]() -> Result<Score> {
        Score s;
        auto root = std::make_shared<Root>();
        root->document_id = parts.document_id;
        root->schema = parts.schema;
        root->metadata = parts.metadata;
        root->project = parts.project;
        root->children = parts.root_children;
        // T-M01-06g: the last-resolved font records (SPEC-001-R-219).
        JM_TRY(detail::check_font_records(parts.font_records));
        root->font_records = parts.font_records;
        s.root_ = std::move(root);
        s.allocator_ = parts.allocator;
        for (const Object& o : parts.objects) {
            JM_TRY(check_object_values(o.data));
            if (s.objects_.contains(o.id)) {
                return core::fail(detail::invariant("SPEC-001-INV-001", o.id));
            }
            JM_ASSIGN(s.objects_, s.objects_.set(o.id, StoredObject::make(o)));
        }
        JM_ASSIGN(s.reverse_, ScoreAccess::recompute_reverse(s));
        return s;
    });
}

Result<Score::Parts> Score::to_parts() const noexcept {
    return detail::guarded<Result<Parts>>("score.to_parts", [&]() -> Result<Parts> {
        Parts p;
        p.document_id = root_->document_id;
        p.schema = root_->schema;
        p.allocator = allocator_;
        p.metadata = root_->metadata;
        p.project = root_->project;
        p.root_children = root_->children;
        p.font_records = root_->font_records; // T-M01-06g
        p.objects.reserve(objects_.size());
        for (const auto& entry : objects_) {
            p.objects.push_back(entry.second.get().to_object());
        }
        std::sort(p.objects.begin(), p.objects.end(),
                  [](const Object& a, const Object& b) { return a.id < b.id; });
        return p;
    });
}

std::span<const Id> Score::children(Id owner, Slot slot) const noexcept {
    if (!owner.is_valid()) {
        if (!slot_is_root(slot)) {
            return {};
        }
        return root_->children[root_index(slot)];
    }
    ObjectRef o = find(owner);
    if (o == nullptr) {
        return {};
    }
    const std::vector<Id>* list = children_of(o->data, slot);
    if (list == nullptr) {
        return {};
    }
    return *list;
}

bool canonically_equal(const Score& a, const Score& b, CompareAllocator allocator,
                       CompareSaveStamps stamps) noexcept {
    if (allocator == CompareAllocator::yes && !(a.allocator() == b.allocator())) {
        return false;
    }
    if (!roots_equal(ScoreAccess::root(a), ScoreAccess::root(b), stamps)) {
        return false;
    }
    // The same IDs with equal objects. T-M01-12: the tables are compared
    // together (their shapes are functions of their key sets), skipping the
    // nodes and objects the two versions share.
    return ScoreAccess::objects(a) == ScoreAccess::objects(b);
}

bool operator==(const Score& a, const Score& b) noexcept {
    return canonically_equal(a, b, CompareAllocator::yes, CompareSaveStamps::yes);
}

Result<Score> apply_save_stamps(const Score& score, const SaveStamps& stamps) noexcept {
    if ((stamps.last_modified && !is_iso8601_date(*stamps.last_modified)) ||
        (stamps.new_document_id && !stamps.new_document_id->is_valid())) {
        return core::fail(detail::precondition("apply_save_stamps"));
    }
    return detail::guarded<Result<Score>>("apply_save_stamps", [&]() -> Result<Score> {
        Score s = score;
        auto root = std::make_shared<ScoreAccess::Root>(ScoreAccess::root(score));
        if (stamps.last_modified) {
            root->metadata.last_modified = stamps.last_modified;
        }
        if (stamps.saved_by) {
            root->metadata.saved_by = stamps.saved_by;
        }
        if (stamps.project) {
            root->project = *stamps.project;
        }
        if (stamps.new_document_id) {
            root->document_id = *stamps.new_document_id;
        }
        if (stamps.fonts) {
            // T-M01-06g (SPEC-001-R-219, SPEC-031-R-116).
            JM_ASSIGN(root->font_records, refresh_font_records(root->font_records, *stamps.fonts));
        }
        ScoreAccess::set_root(s, std::move(root));
        return s;
    });
}

} // namespace jubelle::model
