// Property tests of the history against a reference oracle (SPEC-020-R-100
// to R-102), with seeded random action sequences.
//
// The oracle keeps a full canonical serialisation of every node and its own
// copy of the tree, current, saved and preferred children; it predicts every
// commit's outcome (new step, merge, merged out, no step) from the merge
// rules of SPEC-020-R-21 and R-22 independently of the editor.
#include "support.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <functional>
#include <map>
#include <random>
#include <sstream>
#include <string_view>

using namespace edtest;

namespace {

struct Oracle {
    struct ONode {
        NodeNumber parent = no_node;
        std::vector<NodeNumber> children;
        NodeNumber preferred = no_node;
        std::string dump;
    };
    std::map<NodeNumber, ONode> nodes;
    NodeNumber root = no_node, current = no_node, saved = no_node;
    std::optional<MergeKey> session;
    NodeNumber session_node = no_node;
    std::int64_t session_last = 0;

    bool dirty() const { return saved == no_node || saved != current; }
    void end_session() { session.reset(); }
};

class Driver {
public:
    Driver(std::uint64_t seed, int actions, bool small_budgets)
        : rng_(seed), seed_(seed), actions_(actions), small_budgets_(small_budgets) {
        oracle_.root = oracle_.current = h_.editor->history().root();
        oracle_.nodes[oracle_.root].dump = h_.dump();
    }

    // Runs the sequence; returns an empty string or the first failure.
    std::string run() {
        for (int i = 0; i < actions_; ++i) {
            step_ = i;
            act();
            h_.document->collect(); // retired revisions (the test services never schedule it)
            if (!error_.empty()) return error_;
            verify();
            if (!error_.empty()) return error_;
        }
        return {};
    }

private:
    Harness h_;
    Oracle oracle_;
    std::mt19937_64 rng_;
    std::uint64_t seed_;
    int actions_;
    bool small_budgets_;
    int step_ = 0;
    std::string last_action_;
    std::string error_;
    std::uint64_t token_ = 1;
    std::uint64_t pending_save_ = no_node;

    std::uint64_t pick(std::uint64_t n) { return n ? rng_() % n : 0; }
    void fail(const std::string& what) {
        if (!error_.empty()) return;
        std::ostringstream o;
        o << "seed " << seed_ << " action " << step_ << " (" << last_action_ << "): " << what;
        error_ = o.str();
    }

    // --- commits ------------------------------------------------------
    void commit(std::vector<Primitive> prims, const char* key, std::optional<MergeKey> merge,
                Origin origin = Origin::user_command) {
        const std::string before = h_.dump();
        auto r = Harness::request(std::move(prims), key);
        r.merge = merge;
        r.origin = origin;
        const auto now = h_.clock.mono;
        const auto nodes_before = h_.editor->history().size();
        auto result = h_.editor->commit(std::move(r));
        const std::string after = h_.dump();
        if (!result) {
            // SPEC-020-R-03: nothing changes.
            if (after != before) fail("failed commit changed the document");
            if (h_.editor->history().size() != nodes_before) fail("failed commit changed the history");
            return;
        }
        auto& o = oracle_;
        if (o.session && now - o.session_last > 30'000) o.end_session();
        if (after == before) {
            if (result->outcome != CommitOutcome::no_step) fail("no-op commit made a step");
            return;
        }
        const bool merge_ok = merge && o.session && *o.session == *merge && o.session_node == o.current &&
                              o.current != o.root && o.nodes[o.current].children.empty() &&
                              o.current != o.saved && origin != Origin::script && origin != Origin::generator;
        if (merge_ok) {
            const NodeNumber parent = o.nodes[o.current].parent;
            if (after == o.nodes[parent].dump) {
                if (result->outcome != CommitOutcome::merged_out) fail("expected merged_out");
                auto& pk = o.nodes[parent].children;
                pk.erase(std::remove(pk.begin(), pk.end(), o.current), pk.end());
                if (o.nodes[parent].preferred == o.current) o.nodes[parent].preferred = no_node;
                o.nodes.erase(o.current);
                o.current = parent;
                o.end_session();
            } else {
                if (result->outcome != CommitOutcome::merged) fail("expected merged");
                o.nodes[o.current].dump = after;
                o.session_last = now;
            }
            return;
        }
        if (result->outcome != CommitOutcome::new_step) {
            fail("expected new_step");
            return;
        }
        const NodeNumber n = result->node;
        if (o.nodes.count(n)) fail("node number reused");
        o.nodes[n].parent = o.current;
        o.nodes[n].dump = after;
        o.nodes[o.current].children.push_back(n);
        o.nodes[o.current].preferred = n;
        o.current = n;
        if (merge && origin != Origin::script && origin != Origin::generator) {
            o.session = merge;
            o.session_node = n;
            o.session_last = now;
        } else {
            o.end_session();
        }
    }

    // --- moves ----------------------------------------------------------
    void apply_move(NodeNumber target) {
        auto& o = oracle_;
        // Oracle path: walk up from current to the common ancestor.
        std::vector<NodeNumber> up_chain;
        for (NodeNumber n = o.current; n != no_node; n = o.nodes[n].parent) up_chain.push_back(n);
        std::vector<NodeNumber> down;
        NodeNumber meet = target;
        while (std::find(up_chain.begin(), up_chain.end(), meet) == up_chain.end()) {
            down.push_back(meet);
            meet = o.nodes[meet].parent;
        }
        for (NodeNumber n = o.current; n != meet; n = o.nodes[n].parent) o.nodes[o.nodes[n].parent].preferred = n;
        for (NodeNumber n : down) o.nodes[o.nodes[n].parent].preferred = n;
        o.current = target;
        o.end_session();
    }
    void undo() {
        auto& o = oracle_;
        const bool expect = o.current != o.root;
        if (h_.editor->can_undo() != expect) fail("can_undo differs");
        auto r = h_.editor->undo();
        if (static_cast<bool>(r) != expect) fail("undo outcome");
        if (r) apply_move(o.nodes[o.current].parent); // an unavailable Undo ends nothing
    }
    void redo() {
        auto& o = oracle_;
        const bool expect = o.nodes[o.current].preferred != no_node;
        if (h_.editor->can_redo() != expect) fail("can_redo differs");
        auto r = h_.editor->redo();
        if (static_cast<bool>(r) != expect) fail("redo outcome");
        if (r) apply_move(o.nodes[o.current].preferred);
    }
    void jump() {
        auto& o = oracle_;
        auto it = o.nodes.begin();
        std::advance(it, static_cast<long>(pick(o.nodes.size())));
        const NodeNumber target = it->first;
        auto r = h_.editor->jump(target);
        if (target == o.current) {
            if (r) fail("jump to current succeeded");
            return;
        }
        if (!r) fail("jump failed");
        else apply_move(target);
    }

    // --- one random action ---------------------------------------------
    void act() {
        auto& o = oracle_;
        const auto layouts = h_.layouts();
        switch (pick(small_budgets_ ? 22 : 20)) {
        case 0:
        case 1:
        case 2: {
            last_action_ = "type title";
            const std::string pool[] = {"", "A", "Al", "All", "Alle", "Allegro"};
            commit({h_.set_title(pool[pick(6)])}, "edit-text", MergeKey{"text:title", token_});
            h_.clock.advance(static_cast<std::int64_t>(pick(500)));
            break;
        }
        case 3: {
            last_action_ = "subtitle";
            const char* pool[] = {"x", "y", "z"};
            commit({h_.set_subtitle(pool[pick(3)])}, "edit-subtitle", std::nullopt);
            break;
        }
        case 4: {
            last_action_ = "pitch";
            const Letter letters[] = {Letter::C, Letter::D, Letter::E, Letter::F, Letter::G};
            commit(h_.pitch(letters[pick(5)], 3 + static_cast<int>(pick(3))), "change-pitch", std::nullopt);
            break;
        }
        case 5: {
            last_action_ = "create layout";
            commit(h_.new_layout("L" + std::to_string(pick(3))), "create-layout", std::nullopt);
            break;
        }
        case 6: {
            last_action_ = "delete layout";
            const Id id = layouts[pick(layouts.size())];
            auto plan = plan_delete(h_.score(), id);
            if (plan) commit(std::move(plan).value(), "delete-layout", std::nullopt);
            break;
        }
        case 7: {
            last_action_ = "rename layout (fader-like merge)";
            const Id id = layouts[pick(layouts.size())];
            auto set = make_set(h_.score(), id, Property::layout_name, std::string("N" + std::to_string(pick(4))));
            if (set) commit({*set}, "rename-layout", MergeKey{"field:layout-name", token_});
            break;
        }
        case 8: {
            last_action_ = "move layout";
            const Id id = layouts[pick(layouts.size())];
            auto mv = make_move(h_.score(), id, Id(), Slot::score_layouts, pick(layouts.size()));
            if (mv) commit({*mv}, "move-layout", std::nullopt);
            break;
        }
        case 9: {
            last_action_ = "script";
            const char* pool[] = {"Bach", "Ellington"};
            commit({make_set(h_.score(), Id(), Property::score_composer, std::optional<std::string>(pool[pick(2)])).value()},
                   "script-run", MergeKey{"text:title", token_}, Origin::script);
            break;
        }
        case 10:
            last_action_ = "allocate";
            commit({AllocateIdsPrimitive{1 + pick(3)}}, "allocate", std::nullopt);
            break;
        case 11:
        case 12:
            last_action_ = "undo";
            undo();
            break;
        case 13:
            last_action_ = "redo";
            redo();
            break;
        case 14:
            last_action_ = "jump";
            jump();
            break;
        case 15:
            last_action_ = "end session";
            h_.editor->end_session();
            o.end_session();
            ++token_;
            break;
        case 16:
            last_action_ = "pause";
            h_.clock.advance(pick(2) ? 30'001 : 29'000);
            break;
        case 17: {
            last_action_ = "begin save";
            pending_save_ = h_.editor->begin_save();
            o.end_session();
            if (pending_save_ != o.current) fail("save snapshot node");
            break;
        }
        case 18: {
            last_action_ = "save result";
            if (pending_save_ == no_node) break;
            const auto outcome = pick(4);
            if (outcome == 0) {
                h_.editor->save_failed(pending_save_);
            } else {
                SaveStamps stamps;
                stamps.saved_by = "0.0.1";
                if (outcome == 3) stamps.new_document_id = DocumentId::from_random_bytes({});
                if (!h_.editor->saved(pending_save_, stamps)) fail("save stamps");
                o.saved = o.nodes.count(pending_save_) ? pending_save_ : no_node;
                o.end_session();
            }
            pending_save_ = no_node;
            break;
        }
        case 19:
            if (pick(2)) {
                last_action_ = "barrier";
                h_.editor->barrier();
                o.end_session();
            } else {
                last_action_ = "external change";
                h_.editor->external_change();
                o.saved = no_node;
            }
            break;
        case 20:
        case 21: {
            last_action_ = "budget";
            const auto bytes = h_.editor->history().accounted_bytes();
            h_.editor->set_budget(pick(3) == 0 ? History::default_budget : bytes / 2 + 1);
            break;
        }
        }
    }

    // --- checks after every action (SPEC-020-R-101 items 1 to 4) --------
    void verify() {
        auto& o = oracle_;
        const auto& hist = h_.editor->history();
        // Pruning: drop what the editor dropped, then check the policy.
        std::vector<NodeNumber> gone;
        for (const auto& [n, x] : o.nodes)
            if (!hist.retained(n)) gone.push_back(n);
        if (!gone.empty()) {
            std::size_t depth = 0;
            for (NodeNumber n = o.current; n != o.root; n = o.nodes[n].parent) ++depth;
            for (NodeNumber n : gone) {
                if (n == o.current) fail("pruned the current node");
            }
            std::size_t kept = 0;
            for (NodeNumber n = o.current; n != hist.root() && n != no_node; n = o.nodes[n].parent) ++kept;
            if (kept < std::min(depth, History::protected_steps)) fail("pruned a protected step");
            for (NodeNumber n : gone) {
                const NodeNumber p = o.nodes[n].parent;
                if (o.nodes.count(p)) {
                    auto& pk = o.nodes[p].children;
                    pk.erase(std::remove(pk.begin(), pk.end(), n), pk.end());
                    if (o.nodes[p].preferred == n) o.nodes[p].preferred = no_node;
                }
                if (o.saved == n) o.saved = no_node;
            }
            for (NodeNumber n : gone) o.nodes.erase(n);
            o.root = hist.root();
            o.nodes[o.root].parent = no_node;
        }
        // Structure equals the oracle.
        if (hist.root() != o.root || hist.current() != o.current || hist.saved() != o.saved)
            fail("root/current/saved differ");
        if (hist.size() != o.nodes.size()) fail("node count differs");
        for (const auto& [n, x] : o.nodes) {
            const Node* real = hist.node(n);
            if (!real) {
                fail("oracle node missing");
                break;
            }
            if (real->parent != x.parent || real->children != x.children || real->preferred != x.preferred)
                fail("tree shape differs");
        }
        // 1. The document equals the oracle's state for the current node.
        if (h_.dump() != o.nodes[o.current].dump) fail("document differs from the oracle");
        // 2. Dirty flag.
        if (h_.editor->is_dirty() != o.dirty()) fail("dirty flag differs");
        // 3. The full validator.
        if (!validate_document(h_.score())) fail("validator");
        // 4. INV-01 to INV-05.
        if (auto inv = h_.editor->check_invariants(); !inv.empty()) fail("invariant " + inv);
    }
};

std::uint64_t env_or(const char* name, std::uint64_t fallback) {
    if (const char* v = std::getenv(name)) return std::strtoull(v, nullptr, 10);
    return fallback;
}

// Run sizes per build flavour. [confirm] Each model transaction validates
// the whole document (T-M01-06h), so the full counts run in the Release job;
// the unoptimised and sanitizer jobs run reduced counts to stay within their
// time limit. The environment variables override every count.
enum class Tier { full, reduced, thread_sanitizer };
Tier tier() {
#if defined(__has_feature)
#if __has_feature(thread_sanitizer)
    return Tier::thread_sanitizer;
#endif
#endif
    return std::string_view(JUBELLE_BUILD_FLAVOUR) == "Release" ? Tier::full : Tier::reduced;
}
std::uint64_t sized(const char* env, std::uint64_t full, std::uint64_t reduced, std::uint64_t tsan) {
    const Tier t = tier();
    return env_or(env, t == Tier::full ? full : t == Tier::reduced ? reduced : tsan);
}

} // namespace

TEST_CASE("SPEC-020-R-100 SPEC-020-R-101 SPEC-020-INV-01 SPEC-020-INV-02 SPEC-020-INV-03 SPEC-020-INV-04 SPEC-020-INV-05 random action sequences agree with the oracle") {
    // [confirm] SPEC-020-R-101 asks for >= 100 sequences of 10,000 actions per
    // CI run. Release runs 100 sequences of 1,000 actions; the other jobs
    // fewer (see tier()); nightly runs raise both through
    // JUBELLE_HISTORY_ORACLE_SEQUENCES and JUBELLE_HISTORY_ORACLE_ACTIONS.
    const auto sequences = sized("JUBELLE_HISTORY_ORACLE_SEQUENCES", 100, 20, 8);
    const auto actions = static_cast<int>(env_or("JUBELLE_HISTORY_ORACLE_ACTIONS", 1000));
    for (std::uint64_t seed = 1; seed <= sequences; ++seed) {
        Driver d(seed, actions, seed % 2 == 0);
        const auto error = d.run();
        INFO(error);
        REQUIRE(error.empty());
    }
}

// The M02 exit criterion (SPEC-020-R-102, R-08, SPEC-001-R-208): for seeded
// random command sequences, undoing every step gives the original document,
// redoing restores every step's state, undo then redo of each step is the
// identity, and a jump to a retained node and back is the identity.
namespace {

// A port that applies the model's primitives directly (apply_all), without
// the transaction layer's document validation and snapshot publication. It
// keeps the exactness run over 10^5 sequences inside every CI job's time;
// the same property also runs through ModelDocument below.
struct PrimitivePort final : ModelPort {
    Score score;
    RevisionNumber revision = 0;
    explicit PrimitivePort(Score s) : score(std::move(s)) {}
    jubelle::core::Result<std::shared_ptr<const ChangeSet>> apply(std::string label, std::vector<Primitive> p) noexcept {
        auto next = apply_all(score, p);
        if (!next) return jubelle::core::fail(next.error());
        const bool undoable = std::any_of(p.begin(), p.end(), [](const Primitive& x) {
            return !std::holds_alternative<AllocateIdsPrimitive>(x);
        });
        auto change = std::make_shared<const ChangeSet>(
            ChangeSet{score.document_id(), revision, revision + 1, std::move(label), std::move(p), {}, undoable});
        score = std::move(next).value();
        ++revision;
        return change;
    }
    jubelle::core::Result<std::shared_ptr<const ChangeSet>> submit(TransactionRequest r) noexcept override {
        return apply(std::move(r.label), std::move(r.primitives));
    }
    jubelle::core::Result<std::shared_ptr<const ChangeSet>> replay(std::string label, std::vector<Primitive> p) noexcept override {
        return apply(std::move(label), std::move(p));
    }
    jubelle::core::Result<std::shared_ptr<const ChangeSet>> save_stamps(const SaveStamps& stamps) noexcept override {
        auto next = apply_save_stamps(score, stamps);
        if (!next) return jubelle::core::fail(next.error());
        score = std::move(next).value();
        return std::make_shared<const ChangeSet>(ChangeSet{score.document_id(), revision, revision + 1, "save", {}, {}, false});
    }
    jubelle::core::Result<DocumentState> current() noexcept override { return DocumentState{revision, score}; }
};

std::string exactness(std::uint64_t seed, ModelPort& port, Clock& clock, const FixtureIds& ids) {
    Editor editor(port, clock, Harness::test_options());
    auto now = [&] { return port.current().value().score; };
    std::mt19937_64 rng(seed);
    auto pick = [&](std::uint64_t n) { return n ? rng() % n : 0; };
    auto same = [](const Score& a, const Score& b) {
        return canonically_equal(a, b, CompareAllocator::no, CompareSaveStamps::no);
    };
    std::map<NodeNumber, Score> state;
    const Score original = now();
    state.insert_or_assign(editor.history().root(), original);
    const int length = 4 + static_cast<int>(pick(9));
    std::uint64_t token = 1;
    for (int i = 0; i < length; ++i) {
        const Score s = now();
        const auto list = s.children(Id(), Slot::score_layouts);
        const std::vector<Id> layouts(list.begin(), list.end());
        std::vector<Primitive> prims;
        std::optional<MergeKey> merge;
        auto set = [&](Property p, std::string v) {
            prims = {make_set(s, Id(), p, std::optional<std::string>(std::move(v))).value()};
        };
        switch (pick(10)) {
        case 0: set(Property::score_title, std::string(1 + pick(3), 'a')); merge = MergeKey{"t", token}; break;
        case 1: set(Property::score_subtitle, pick(2) ? "s" : "t"); break;
        case 2: {
            auto items = subtree_of(s, ids.event).value();
            std::get<NoteData>(items.back().data).pitch =
                SpelledPitch::make(pick(2) ? Letter::A : Letter::B, Rational(), 3 + static_cast<int>(pick(3))).value();
            prims = {make_replace_items(s, ids.voice, {items}).value()};
            break;
        }
        case 3: prims = plan_create_layout(s, LayoutKind::custom, "X", {ids.player}).value().primitives; break;
        case 4: if (layouts.size() > 2) if (auto p = plan_delete(s, layouts.back())) prims = *p; break;
        case 5:
            if (auto m = make_move(s, layouts[pick(layouts.size())], Id(), Slot::score_layouts, pick(layouts.size())))
                prims = {*m};
            break;
        case 6: if (editor.can_undo() && !editor.undo()) return "undo failed"; continue;
        case 7: if (editor.can_redo() && !editor.redo()) return "redo failed"; continue;
        case 8:
            if (auto m = make_set(s, layouts[pick(layouts.size())], Property::layout_name, std::string(pick(2) ? "P" : "Q")))
                prims = {*m};
            merge = MergeKey{"name", token};
            break;
        default: ++token; editor.end_session(); continue;
        }
        if (prims.empty()) continue;
        auto r = Harness::request(std::move(prims));
        r.merge = merge;
        auto c = editor.commit(std::move(r));
        if (!c) continue; // refused by the model: nothing changed (the oracle test checks this)
        if (c->outcome == CommitOutcome::new_step || c->outcome == CommitOutcome::merged)
            state.insert_or_assign(editor.history().current(), now());
        // Undo then redo of this single step is the identity.
        if (editor.can_undo() && pick(2)) {
            const NodeNumber here = editor.history().current();
            if (!editor.undo() || !editor.redo()) return "undo/redo of a step failed";
            if (!same(now(), state.at(here))) return "undo then redo is not the identity";
            ++token; // the move ended the session
        }
    }
    // A jump to a random retained node and back is the identity.
    {
        const NodeNumber here = editor.history().current();
        auto it = state.begin();
        std::advance(it, static_cast<long>(pick(state.size())));
        if (editor.history().retained(it->first) && it->first != here) {
            if (!editor.jump(it->first)) return "jump failed";
            if (!same(now(), it->second)) return "jump target differs";
            if (!editor.jump(here)) return "jump back failed";
            if (!same(now(), state.at(here))) return "jump and back is not the identity";
        }
    }
    // Undo everything: the original document (allocator excepted, R-08).
    while (editor.can_undo())
        if (!editor.undo()) return "undo failed";
    if (editor.history().current() != editor.history().root()) return "not at the root";
    if (!same(now(), original)) return "undo all differs from the original";
    // Redo everything along the main line: each step's state.
    while (editor.can_redo()) {
        if (!editor.redo()) return "redo failed";
        if (!same(now(), state.at(editor.history().current()))) return "redo differs from the step's state";
    }
    // Back to the original for the next sequence: one jump.
    if (editor.history().current() != editor.history().root()) {
        if (!editor.jump(editor.history().root())) return "jump to the root failed";
        if (!same(now(), original)) return "jump to the root differs";
    }
    return {};
}

void run_exactness(ModelPort& port, Clock& clock, const FixtureIds& ids, std::uint64_t first, std::uint64_t count,
                   const std::function<void()>& between = {}) {
    std::uint64_t failures = 0;
    std::string message;
    for (std::uint64_t seed = first; seed < first + count; ++seed) {
        auto e = exactness(seed, port, clock, ids);
        if (!e.empty() && failures++ == 0) message = "seed " + std::to_string(seed) + ": " + e;
        if (between) between();
    }
    INFO(message);
    CHECK(failures == 0);
}

} // namespace

TEST_CASE("SPEC-020-R-102 SPEC-020-R-08 undo exactness over seeded sequences on the model primitives (M02 exit criterion)") {
    ManualClock clock;
    FixtureIds ids;
    PrimitivePort port(fixture(&ids));
    run_exactness(port, clock, ids, 1, sized("JUBELLE_HISTORY_EXACTNESS_SEQUENCES", 100'000, 10'000, 3'000));
}

TEST_CASE("SPEC-020-R-102 SPEC-020-R-08 undo exactness through the model's transactions (ModelDocument)") {
    // 100,000 sequences in Release; fewer in the other jobs (see tier()).
    Harness h;
    // The test's services never schedule reclamation, so retired revisions
    // are reclaimed here, between sequences.
    run_exactness(*h.port, h.clock, h.ids, 1'000'001, sized("JUBELLE_HISTORY_MODEL_SEQUENCES", 100'000, 1'000, 300),
                  [&] { h.document->collect(); });
}
