// jubelle_editing: the history of one document (SPEC-020 section 5).
//
// A rooted tree of nodes (document states); each non-root node carries the
// step that leads to it from its parent (SPEC-020 section 4, D1). This class
// is pure bookkeeping: it never touches the document. The editor
// (jubelle/editing/editor.h) applies steps through the model's transactions
// and then updates the history to match.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/editing/selection.h"
#include "jubelle/editing/step_name.h"
#include "jubelle/model/primitive.h"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace jubelle::editing {

// Node number: 64-bit, per document, monotonic, never reused; 0 = none.
using NodeNumber = std::uint64_t;
inline constexpr NodeNumber no_node = 0;

// SPEC-020-R-04 item 5.
enum class Origin : std::uint8_t { user_command, script, recording, generator, recovery, plugin };

// SPEC-021-R-012: a partial completion, kept with the step's details.
struct PartialReport {
    std::uint64_t done = 0;
    std::uint64_t left_out = 0;
    std::vector<std::string> first_locations; // at most five, displayed form
    friend bool operator==(const PartialReport&, const PartialReport&) = default;
};

// SPEC-020-R-04. A step never holds a copy of the document: only the change
// set's primitives (with their inverse data) in application order.
struct Step {
    std::shared_ptr<const std::vector<model::Primitive>> primitives;
    StepName name;
    std::int64_t first_commit_ms = 0; // wall clock, display only
    std::int64_t last_commit_ms = 0;
    Selection before, after;
    Origin origin = Origin::user_command;
    std::string script_name; // origin script only
    std::uint64_t size = 0;  // accounted bytes (SPEC-020-R-33)
    std::optional<PartialReport> details;
};

struct Node {
    NodeNumber number = no_node;
    NodeNumber parent = no_node;
    std::vector<NodeNumber> children; // in creation order
    NodeNumber preferred = no_node;   // most recently created or visited child
    std::shared_ptr<const Step> step; // null at the root
    bool unavailable = false;         // SPEC-020-R-37
    std::uint64_t last_visit = 0;     // order of becoming current
};

// The accounted size of a step (SPEC-020-R-33): the memory held only by the
// step. [confirm] SPEC-020-R-33, R-113: an estimate from object counts and
// string lengths; the +-25 % accuracy against a measured value is not yet
// measured (no allocator instrumentation exists in this layer).
std::uint64_t estimate_step_size(const std::vector<model::Primitive>& primitives) noexcept;

// What a move does: steps undone (inverses, going up, in that order) and
// steps redone (going down, in that order).
struct Path {
    std::vector<NodeNumber> up;   // nodes whose step is undone, current first
    std::vector<NodeNumber> down; // nodes whose step is redone, nearest first
};

struct PruneReport {
    std::vector<NodeNumber> removed;
    bool saved_cleared = false;
    bool root_moved = false;
};

class History {
public:
    // The protected minimum of SPEC-020-R-34 `[confirm]`.
    static constexpr std::size_t protected_steps = 20;
    // SPEC-020-R-32 default budget, and the configurable range `[owner]` Q-05.
    static constexpr std::uint64_t default_budget = 256ull << 20;
    static constexpr std::uint64_t min_budget = 32ull << 20;
    static constexpr std::uint64_t max_budget = 4ull << 30;

    History();

    NodeNumber root() const noexcept { return root_; }
    NodeNumber current() const noexcept { return current_; }
    NodeNumber saved() const noexcept { return saved_; }
    // nullptr if n is not retained.
    const Node* node(NodeNumber n) const noexcept;
    bool retained(NodeNumber n) const noexcept { return node(n) != nullptr; }
    std::size_t size() const noexcept { return nodes_.size(); }
    std::uint64_t accounted_bytes() const noexcept { return bytes_; }
    bool pruned_once() const noexcept { return pruned_once_; }

    // SPEC-020-R-26, INV-03: dirty iff there is no saved node or it is not
    // the current node.
    bool dirty() const noexcept { return saved_ == no_node || saved_ != current_; }

    // SPEC-020-R-06/R-07 availability (ignoring modal and working states,
    // which the editor adds).
    bool can_undo() const noexcept;
    bool can_redo() const noexcept;

    // SPEC-020-R-02, R-19: a new child of the current node, which becomes
    // current and its parent's preferred child; older children stay as
    // branches.
    NodeNumber add_child(std::shared_ptr<const Step> step);
    // SPEC-020-R-21: the current step replaced by its merged version.
    void replace_current_step(std::shared_ptr<const Step> step);
    // SPEC-020-R-25: the current node (a leaf, not the root) removed and its
    // parent made current.
    void remove_current_leaf();

    // The path from the current node to `target` through their nearest
    // common ancestor (SPEC-020-R-09). nullopt if target is not retained or a
    // step on the path is unavailable.
    std::optional<Path> path_to(NodeNumber target) const;
    // After a successful move: target becomes current; every edge walked
    // makes the child its parent's preferred child (SPEC-020-R-06 item 3,
    // R-07, section 4 "Main line").
    void move_to(NodeNumber target, const Path& path);

    // SPEC-020-R-27, R-29 to R-31, R-131.
    void set_saved(NodeNumber n) noexcept;
    void clear_saved() noexcept { saved_ = no_node; }

    // SPEC-020-R-37: `n` and every ancestor (an undo failed at n), or `n`
    // and its whole subtree (a redo failed at n).
    void mark_unavailable_upwards(NodeNumber n);
    void mark_unavailable_subtree(NodeNumber n);

    // SPEC-020-R-34, R-118: discard steps until accounted_bytes() <= budget:
    // (1) branches, leaves first, oldest last visit first; (2) main-line
    // steps from the root forward, keeping the `protected_steps` most recent
    // steps behind the current node; (3) [confirm] steps ahead of the current
    // node on the redo path, farthest first (SPEC-020-R-34 does not order
    // them; after a commit there are none, but a smaller budget can be set
    // at any time). Pruning never changes the document.
    PruneReport prune(std::uint64_t budget);

    // Steps released by pruning, to be destroyed away from the editing path
    // (SPEC-020-R-35). The editor hands them to whoever frees memory.
    std::vector<std::shared_ptr<const Step>> take_released() noexcept;

    // The main line: root to current, then on through preferred children.
    std::vector<NodeNumber> main_line() const;

    // SPEC-020-INV-01, INV-03 (as stored), INV-04, INV-05 for `budget`.
    // Returns the first violated invariant's ID, or empty.
    std::string check_invariants(std::uint64_t budget) const;

private:
    Node* mut(NodeNumber n) noexcept;
    void erase(NodeNumber n);
    std::size_t depth_from_root(NodeNumber n) const;

    std::map<NodeNumber, Node> nodes_;
    NodeNumber next_ = 1;
    NodeNumber root_ = no_node;
    NodeNumber current_ = no_node;
    NodeNumber saved_ = no_node;
    std::uint64_t bytes_ = 0;
    std::uint64_t visits_ = 0;
    bool pruned_once_ = false;
    std::vector<std::shared_ptr<const Step>> released_;
};

// SPEC-020-R-36 (History panel, `[owner]` Q-04): the panel's content for a
// history. The panel itself is interface work; this is the data it lists,
// with the same names as the Edit menu.
struct PanelEntry {
    enum class Kind : std::uint8_t { start, step, branch };
    Kind kind = Kind::step;
    NodeNumber target = no_node; // where clicking the entry jumps (SPEC-020-R-09)
    StepName name;               // step entries
    std::int64_t time_ms = 0;    // step: last commit; branch: latest commit in it
    std::optional<PartialReport> details;
    bool current = false;        // the marker for the current position
    bool saved = false;          // the "Saved" marker
    bool unavailable = false;    // SPEC-020-R-37
    bool earlier_removed = false; // start entry: "Earlier steps were removed to save memory" (R-35)
    std::size_t branch_steps = 0; // branch entries: "3 undone steps"
};
// The start entry (the root), then each main-line step in order; after
// each main-line node, one collapsed entry per branch leaving it.
// [confirm] SPEC-020-R-36 does not say where a click on a collapsed branch
// goes; here it goes to the branch's tip (its own preferred path), the most
// recent state of that work.
std::vector<PanelEntry> panel_entries(const History& history);

} // namespace jubelle::editing
