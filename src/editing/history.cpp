// The history tree (SPEC-020 sections 4 and 5).
#include "jubelle/editing/history.h"

#include <algorithm>
#include <functional>
#include <queue>
#include <set>

namespace jubelle::editing {

namespace {
using model::Primitive;

std::uint64_t subtree_bytes(const model::Subtree& subtree) noexcept {
    // [confirm] SPEC-020-R-33: an object costs its table entry plus a fixed
    // allowance for the strings and lists its data owns.
    return subtree.size() * (sizeof(model::Object) + 64);
}
} // namespace

std::uint64_t estimate_step_size(const std::vector<Primitive>& primitives) noexcept {
    std::uint64_t bytes = sizeof(Step) + sizeof(std::vector<Primitive>);
    for (const auto& p : primitives) {
        bytes += sizeof(Primitive);
        std::visit(
            [&](const auto& v) {
                using T = std::decay_t<decltype(v)>;
                if constexpr (std::is_same_v<T, model::CreatePrimitive> ||
                              std::is_same_v<T, model::DeletePrimitive>) {
                    bytes += subtree_bytes(v.subtree);
                } else if constexpr (std::is_same_v<T, model::ReplaceItemsPrimitive>) {
                    for (const auto& s : v.old_items) bytes += subtree_bytes(s);
                    for (const auto& s : v.new_items) bytes += subtree_bytes(s);
                } else if constexpr (std::is_same_v<T, model::SetPrimitive>) {
                    bytes += 2 * 32; // value payloads beyond the variant itself
                }
            },
            p);
    }
    return bytes;
}

History::History() {
    Node root;
    root.number = next_++;
    root.last_visit = ++visits_;
    root_ = current_ = root.number;
    nodes_.emplace(root.number, std::move(root));
}

const Node* History::node(NodeNumber n) const noexcept {
    auto it = nodes_.find(n);
    return it == nodes_.end() ? nullptr : &it->second;
}
Node* History::mut(NodeNumber n) noexcept {
    auto it = nodes_.find(n);
    return it == nodes_.end() ? nullptr : &it->second;
}

bool History::can_undo() const noexcept {
    const Node* c = node(current_);
    return c && c->number != root_ && !c->unavailable;
}
bool History::can_redo() const noexcept {
    const Node* c = node(current_);
    if (!c || c->preferred == no_node) return false;
    const Node* child = node(c->preferred);
    return child && !child->unavailable;
}

NodeNumber History::add_child(std::shared_ptr<const Step> step) {
    Node n;
    n.number = next_++;
    n.parent = current_;
    bytes_ += step->size;
    n.step = std::move(step);
    n.last_visit = ++visits_;
    Node* parent = mut(current_);
    parent->children.push_back(n.number);
    parent->preferred = n.number;
    current_ = n.number;
    nodes_.emplace(n.number, std::move(n));
    return current_;
}

void History::replace_current_step(std::shared_ptr<const Step> step) {
    Node* c = mut(current_);
    bytes_ -= c->step ? c->step->size : 0;
    bytes_ += step->size;
    if (c->step) released_.push_back(std::move(c->step));
    c->step = std::move(step);
    c->last_visit = ++visits_;
}

void History::erase(NodeNumber n) {
    auto it = nodes_.find(n);
    if (it == nodes_.end()) return;
    Node& gone = it->second;
    if (gone.step) {
        bytes_ -= gone.step->size;
        released_.push_back(std::move(gone.step));
    }
    if (Node* parent = mut(gone.parent)) {
        auto& kids = parent->children;
        kids.erase(std::remove(kids.begin(), kids.end(), n), kids.end());
        // Never hand Redo to an older branch (SPEC-020-R-20).
        if (parent->preferred == n) parent->preferred = no_node;
    }
    if (saved_ == n) saved_ = no_node;
    nodes_.erase(it);
}

void History::remove_current_leaf() {
    Node* c = mut(current_);
    if (!c || c->number == root_ || !c->children.empty()) return;
    const NodeNumber parent = c->parent;
    erase(current_);
    current_ = parent;
    mut(parent)->last_visit = ++visits_;
}

std::optional<Path> History::path_to(NodeNumber target) const {
    if (!retained(target)) return std::nullopt;
    std::set<NodeNumber> ancestors;
    for (NodeNumber n = current_; n != no_node; n = node(n)->parent) ancestors.insert(n);
    std::vector<NodeNumber> down;
    NodeNumber meet = target;
    while (!ancestors.count(meet)) {
        down.push_back(meet);
        meet = node(meet)->parent;
    }
    std::reverse(down.begin(), down.end());
    Path path;
    for (NodeNumber n = current_; n != meet; n = node(n)->parent) path.up.push_back(n);
    path.down = std::move(down);
    for (NodeNumber n : path.up)
        if (node(n)->unavailable) return std::nullopt;
    for (NodeNumber n : path.down)
        if (node(n)->unavailable) return std::nullopt;
    return path;
}

void History::move_to(NodeNumber target, const Path& path) {
    for (NodeNumber n : path.up) {
        Node* x = mut(n);
        mut(x->parent)->preferred = n;
    }
    for (NodeNumber n : path.down) {
        Node* x = mut(n);
        mut(x->parent)->preferred = n;
    }
    current_ = target;
    mut(target)->last_visit = ++visits_;
}

void History::set_saved(NodeNumber n) noexcept {
    saved_ = retained(n) ? n : no_node;
}

void History::mark_unavailable_upwards(NodeNumber n) {
    for (Node* x = mut(n); x && x->number != root_; x = mut(x->parent)) x->unavailable = true;
}
void History::mark_unavailable_subtree(NodeNumber n) {
    std::vector<NodeNumber> stack{n};
    while (!stack.empty()) {
        Node* x = mut(stack.back());
        stack.pop_back();
        if (!x) continue;
        x->unavailable = true;
        stack.insert(stack.end(), x->children.begin(), x->children.end());
    }
}

std::vector<NodeNumber> History::main_line() const {
    std::vector<NodeNumber> line;
    for (NodeNumber n = current_; n != no_node; n = node(n)->parent) line.push_back(n);
    std::reverse(line.begin(), line.end());
    for (NodeNumber n = node(current_)->preferred; n != no_node; n = node(n)->preferred)
        line.push_back(n);
    return line;
}

std::size_t History::depth_from_root(NodeNumber n) const {
    std::size_t d = 0;
    for (; n != root_; n = node(n)->parent) ++d;
    return d;
}

PruneReport History::prune(std::uint64_t budget) {
    PruneReport report;
    if (bytes_ <= budget) return report;
    const NodeNumber saved_before = saved_;
    const auto line = main_line();
    const std::set<NodeNumber> on_line(line.begin(), line.end());

    // (1) Branches: leaves not on the main line, oldest last visit first.
    using Entry = std::pair<std::uint64_t, NodeNumber>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> leaves;
    for (const auto& [n, x] : nodes_)
        if (!on_line.count(n) && x.children.empty()) leaves.emplace(x.last_visit, n);
    while (bytes_ > budget && !leaves.empty()) {
        const NodeNumber n = leaves.top().second;
        leaves.pop();
        const NodeNumber parent = node(n)->parent;
        erase(n);
        report.removed.push_back(n);
        const Node* p = node(parent);
        if (p && !on_line.count(parent) && p->children.empty()) leaves.emplace(p->last_visit, parent);
    }

    // (2) Main-line steps from the root forward, keeping the protected
    // minimum behind the current node. Only reached once no branch is left,
    // so the root has exactly one child here: the next node on the line.
    while (bytes_ > budget && depth_from_root(current_) > protected_steps) {
        Node* old_root = mut(root_);
        const NodeNumber next = old_root->preferred;
        if (next == no_node || old_root->children.size() != 1) break;
        Node* new_root = mut(next);
        bytes_ -= new_root->step->size;
        released_.push_back(std::move(new_root->step));
        new_root->parent = no_node;
        new_root->unavailable = false;
        if (saved_ == root_) saved_ = no_node;
        report.removed.push_back(root_);
        nodes_.erase(root_);
        root_ = next;
        report.root_moved = true;
    }

    // (3) [confirm] The redo path ahead of the current node, farthest first.
    while (bytes_ > budget) {
        const auto ahead = main_line();
        if (ahead.back() == current_) break;
        report.removed.push_back(ahead.back());
        erase(ahead.back());
    }

    report.saved_cleared = saved_before != no_node && saved_ == no_node;
    if (!report.removed.empty()) pruned_once_ = true;
    return report;
}

std::vector<std::shared_ptr<const Step>> History::take_released() noexcept {
    return std::exchange(released_, {});
}

std::string History::check_invariants(std::uint64_t budget) const {
    // INV-01: a tree; unique numbers (map keys); every non-root node has a
    // retained parent that lists it once; no cycles; all reachable.
    const Node* r = node(root_);
    if (!r || r->parent != no_node || r->step) return "SPEC-020-INV-01";
    std::size_t reached = 0;
    std::uint64_t sum = 0;
    std::vector<NodeNumber> stack{root_};
    while (!stack.empty()) {
        const Node* x = node(stack.back());
        stack.pop_back();
        if (!x) return "SPEC-020-INV-01";
        ++reached;
        if (x->number != root_) {
            const Node* p = node(x->parent);
            if (!p || std::count(p->children.begin(), p->children.end(), x->number) != 1 || !x->step)
                return "SPEC-020-INV-01";
            if (x->number <= x->parent) return "SPEC-020-INV-01";
            sum += x->step->size;
        }
        // INV-04: the preferred child is one of the children.
        if (x->preferred != no_node &&
            std::find(x->children.begin(), x->children.end(), x->preferred) == x->children.end())
            return "SPEC-020-INV-04";
        stack.insert(stack.end(), x->children.begin(), x->children.end());
    }
    if (reached != nodes_.size()) return "SPEC-020-INV-01";
    if (!retained(current_)) return "SPEC-020-INV-01";
    // INV-03 as stored: a saved node is retained.
    if (saved_ != no_node && !retained(saved_)) return "SPEC-020-INV-03";
    if (sum != bytes_) return "SPEC-020-INV-05";
    // INV-05: within budget, or only the protected minimum remains (plus
    // nothing that could still be pruned).
    if (bytes_ > budget) {
        if (nodes_.size() - 1 > depth_from_root(current_)) return "SPEC-020-INV-05";
        if (depth_from_root(current_) > protected_steps) return "SPEC-020-INV-05";
    }
    return {};
}

std::vector<PanelEntry> panel_entries(const History& history) {
    std::vector<PanelEntry> out;
    const auto line = history.main_line();
    for (std::size_t i = 0; i < line.size(); ++i) {
        const Node* n = history.node(line[i]);
        PanelEntry e;
        e.target = n->number;
        e.current = n->number == history.current();
        e.saved = n->number == history.saved();
        if (i == 0) {
            e.kind = PanelEntry::Kind::start;
            e.earlier_removed = history.pruned_once();
        } else {
            e.kind = PanelEntry::Kind::step;
            e.name = n->step->name;
            e.time_ms = n->step->last_commit_ms;
            e.details = n->step->details;
            e.unavailable = n->unavailable;
        }
        out.push_back(std::move(e));
        const NodeNumber next = i + 1 < line.size() ? line[i + 1] : no_node;
        for (NodeNumber child : n->children) {
            if (child == next) continue;
            PanelEntry b;
            b.kind = PanelEntry::Kind::branch;
            std::vector<NodeNumber> stack{child};
            while (!stack.empty()) {
                const Node* x = history.node(stack.back());
                stack.pop_back();
                ++b.branch_steps;
                b.time_ms = std::max(b.time_ms, x->step->last_commit_ms);
                b.unavailable = b.unavailable || x->unavailable;
                stack.insert(stack.end(), x->children.begin(), x->children.end());
            }
            NodeNumber tip = child;
            for (const Node* x = history.node(child); x->preferred != no_node; x = history.node(x->preferred))
                tip = x->preferred;
            b.target = tip;
            out.push_back(std::move(b));
        }
    }
    return out;
}

} // namespace jubelle::editing
