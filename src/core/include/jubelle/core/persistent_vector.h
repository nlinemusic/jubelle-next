// jubelle_core: an immutable persistent vector with structural sharing
// (T-M01-02; SPEC-001-R-182, R-183, R-185; SPEC-002-R-25, R-27, R-78).
//
// Design (from the public literature SPEC-001 §2 cites: path copying,
// Driscoll, Sarnak, Sleator and Tarjan 1989; Okasaki 1998; the 32-way array
// mapped trie of Bagwell 2001): the elements are the leaves of a trie in which
// every node has up to 32 children, indexed by successive 5-bit digits of the
// element index, most significant digit at the root. Every operation returns a
// new vector and leaves the original unchanged; the new vector shares every
// node except the copies made along the one root-to-leaf path that changed.
// So:
// - copying a vector (taking a snapshot) is O(1): one reference-count
//   increment, no allocation;
// - set, push_back and pop_back are O(log32 n) time and allocate at most
//   one node per level (a 10^6-element vector has 4 levels);
// - lookups are O(log32 n) and never write shared memory.
//
// Shape: the trie is left-packed and its height is the smallest that holds
// the current size, so a vector's shape is a function of its size only.
// Equality and iteration order (index order) therefore never depend on the
// history of operations (SPEC-002-R-116).
//
// Thread safety: nodes are immutable after construction, so any number of
// threads may read the same vector, or vectors sharing nodes, at the same time
// without locks (SPEC-001-R-182). A vector *object* is like a shared pointer:
// concurrent reads and copies of one object are safe; assigning to an object
// while another thread reads that same object is a data race (hand a copy to
// the other thread instead). Releasing the last reference frees the nodes not
// shared with other versions (SPEC-001-R-185) on the releasing thread; the
// runtime decides where that happens (SPEC-002-R-26).
//
// Errors: operations that can fail return a Result and are noexcept
// (SPEC-002-R-78). Allocation failure is memory.E-NOMEM; an index outside the
// vector is model.E-PRECONDITION; exceeding max_size is model.E-OVERFLOW. On
// failure nothing is leaked and the original vector is unchanged.
#pragma once

#include "jubelle/core/persistent_common.h"
#include "jubelle/core/result.h"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <new>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

namespace jubelle::core {

template <class T>
class PersistentVector {
    static_assert(std::is_copy_constructible_v<T>, "elements are copied when paths are copied");
    static_assert(std::is_nothrow_destructible_v<T>);
    static_assert(alignof(T) <= __STDCPP_DEFAULT_NEW_ALIGNMENT__, "over-aligned elements are not supported");

public:
    using value_type = T;
    using size_type = std::size_t;

    static constexpr unsigned bits_per_level = 5;
    static constexpr std::size_t branching = std::size_t{1} << bits_per_level; // 32
    // Implementation limit on the number of elements.
    static constexpr std::size_t max_size = std::size_t{1} << (sizeof(std::size_t) >= 8 ? 40 : 30);

    PersistentVector() noexcept = default;
    PersistentVector(const PersistentVector& other) noexcept
        : root_(other.root_), size_(other.size_), shift_(other.shift_) {
        if (root_ != nullptr) {
            root_->refs.retain();
        }
    }
    PersistentVector(PersistentVector&& other) noexcept
        : root_(std::exchange(other.root_, nullptr)), size_(std::exchange(other.size_, 0)),
          shift_(std::exchange(other.shift_, 0u)) {}
    PersistentVector& operator=(const PersistentVector& other) noexcept {
        PersistentVector copy(other);
        swap(copy);
        return *this;
    }
    PersistentVector& operator=(PersistentVector&& other) noexcept {
        PersistentVector moved(std::move(other));
        swap(moved);
        return *this;
    }
    ~PersistentVector() { release(root_); }

    void swap(PersistentVector& other) noexcept {
        std::swap(root_, other.root_);
        std::swap(size_, other.size_);
        std::swap(shift_, other.shift_);
    }

    std::size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }

    // The element at index i, or nullptr when i >= size().
    const T* find(std::size_t i) const noexcept {
        if (i >= size_) {
            return nullptr;
        }
        return &leaf_items(leaf_for(i))[i & mask];
    }

    // The element at index i; i >= size() is a contract violation.
    const T& operator[](std::size_t i) const noexcept {
        if (i >= size_) {
            detail::contract_failure("PersistentVector index out of range");
        }
        return leaf_items(leaf_for(i))[i & mask];
    }

    // A vector with element i replaced by value (i < size()).
    [[nodiscard]] Result<PersistentVector> set(std::size_t i, const T& value) const noexcept {
        if (i >= size_) {
            return fail(persistent_detail::precondition_failure("persistent_vector.set"));
        }
        return guarded("persistent_vector.set", [&] {
            Owned root = set_rec(root_, shift_, i, value);
            return PersistentVector(root.take(), size_, shift_);
        });
    }

    // A vector with value appended.
    [[nodiscard]] Result<PersistentVector> push_back(const T& value) const noexcept {
        if (size_ >= max_size) {
            return fail(persistent_detail::overflow_failure("persistent_vector.push_back"));
        }
        return guarded("persistent_vector.push_back", [&] {
            if (root_ == nullptr) {
                Owned leaf(make_leaf(1, [&](std::size_t) -> const T& { return value; }));
                return PersistentVector(leaf.take(), 1, 0);
            }
            if (size_ == capacity(shift_)) {
                // The trie is full: a new root over the old one and a new path.
                Owned path = new_path(shift_, value);
                Node* root = alloc_node(false, 2);
                root_->refs.retain();
                children(root)[0] = root_;
                children(root)[1] = path.take();
                return PersistentVector(root, size_ + 1, shift_ + bits_per_level);
            }
            Owned root = push_rec(root_, shift_, size_, value);
            return PersistentVector(root.take(), size_ + 1, shift_);
        });
    }

    // A vector without its last element (the vector must not be empty).
    [[nodiscard]] Result<PersistentVector> pop_back() const noexcept {
        if (size_ == 0) {
            return fail(persistent_detail::precondition_failure("persistent_vector.pop_back"));
        }
        return guarded("persistent_vector.pop_back", [&] {
            if (size_ == 1) {
                return PersistentVector();
            }
            Owned root = pop_rec(root_, shift_, size_ - 1);
            unsigned shift = shift_;
            // Keep the height minimal (canonical shape).
            while (shift > 0 && root.get()->count == 1) {
                Node* only = children(root.get())[0];
                only->refs.retain();
                root = Owned(only);
                shift -= bits_per_level;
            }
            return PersistentVector(root.take(), size_ - 1, shift);
        });
    }

    // A vector holding a copy of values, built bottom-up in O(n).
    [[nodiscard]] static Result<PersistentVector> from(std::span<const T> values) noexcept {
        if (values.size() > max_size) {
            return fail(persistent_detail::overflow_failure("persistent_vector.from"));
        }
        return guarded("persistent_vector.from", [&] { return build(values); });
    }

    // True when both vectors are the same version (share their root node).
    // Equal contents do not imply this; it is an identity test.
    bool same_root(const PersistentVector& other) const noexcept { return root_ == other.root_; }

    // Element-wise equality; subtrees shared by both vectors are skipped.
    friend bool operator==(const PersistentVector& a, const PersistentVector& b) noexcept
        requires requires(const T& x, const T& y) {
            { x == y } -> std::convertible_to<bool>;
        }
    {
        if (a.size_ != b.size_) {
            return false;
        }
        return a.root_ == b.root_ || equal_rec(a.root_, b.root_, a.shift_);
    }

    class const_iterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = const T*;
        using reference = const T&;

        const_iterator() noexcept = default;
        reference operator*() const noexcept { return leaf_[index_ & mask]; }
        pointer operator->() const noexcept { return &leaf_[index_ & mask]; }
        const_iterator& operator++() noexcept {
            ++index_;
            if ((index_ & mask) == 0 && index_ < vector_->size_) {
                leaf_ = leaf_items(vector_->leaf_for(index_));
            }
            return *this;
        }
        const_iterator operator++(int) noexcept {
            const_iterator before = *this;
            ++*this;
            return before;
        }
        friend bool operator==(const const_iterator& a, const const_iterator& b) noexcept {
            return a.index_ == b.index_;
        }

    private:
        friend class PersistentVector;
        const_iterator(const PersistentVector* vector, std::size_t index) noexcept
            : vector_(vector), index_(index) {
            if (index_ < vector_->size_) {
                leaf_ = leaf_items(vector_->leaf_for(index_));
            }
        }
        const PersistentVector* vector_ = nullptr;
        std::size_t index_ = 0;
        const T* leaf_ = nullptr;
    };

    const_iterator begin() const noexcept { return const_iterator(this, 0); }
    const_iterator end() const noexcept { return const_iterator(this, size_); }

    // Diagnostics for tests and benchmarks: the trie height (levels above the
    // leaves) and the number of nodes reachable from this version.
    unsigned height() const noexcept { return shift_ / bits_per_level; }
    std::size_t reachable_nodes() const noexcept { return root_ == nullptr ? 0 : count_rec(root_); }

private:
    static constexpr std::size_t mask = branching - 1;

    struct Node {
        persistent_detail::RefCount refs;
        std::uint16_t count = 0; // elements (leaf) or children (branch)
        bool leaf = false;
    };
    static constexpr std::size_t items_offset = persistent_detail::round_up(sizeof(Node), alignof(T));
    static constexpr std::size_t children_offset = persistent_detail::round_up(sizeof(Node), alignof(Node*));

    static T* raw_items(Node* n) noexcept {
        return reinterpret_cast<T*>(reinterpret_cast<std::byte*>(n) + items_offset);
    }
    static const T* leaf_items(const Node* n) noexcept {
        return std::launder(reinterpret_cast<const T*>(reinterpret_cast<const std::byte*>(n) + items_offset));
    }
    static Node** children(Node* n) noexcept {
        return reinterpret_cast<Node**>(reinterpret_cast<std::byte*>(n) + children_offset);
    }
    static Node* const* children(const Node* n) noexcept {
        return reinterpret_cast<Node* const*>(reinterpret_cast<const std::byte*>(n) + children_offset);
    }
    static std::size_t node_bytes(bool leaf, std::size_t count) noexcept {
        return leaf ? items_offset + count * sizeof(T) : children_offset + count * sizeof(Node*);
    }
    static std::size_t capacity(unsigned shift) noexcept { return branching << shift; }

    // Allocates a node with its count set and its payload unconstructed
    // (branch slots are written by the caller before the node is used).
    static Node* alloc_node(bool leaf, std::size_t count) {
        void* p = persistent_detail::allocate_node(node_bytes(leaf, count));
        Node* n = ::new (p) Node;
        n->count = static_cast<std::uint16_t>(count);
        n->leaf = leaf;
        return n;
    }

    // Frees one node's own storage and elements (not its children).
    static void destroy_node(Node* n) noexcept {
        const std::size_t bytes = node_bytes(n->leaf, n->count);
        if (n->leaf) {
            T* items = raw_items(n);
            for (std::size_t k = n->count; k > 0; --k) {
                std::launder(items + (k - 1))->~T();
            }
        }
        n->~Node();
        persistent_detail::free_node(n, bytes);
    }

    // Drops one reference; frees the subtree that becomes unreachable,
    // iteratively (SPEC-002-R-27).
    static void release(Node* n) noexcept {
        if (n == nullptr || !n->refs.release()) {
            return;
        }
        Node* stack[persistent_detail::release_stack_capacity];
        std::size_t top = 0;
        stack[top++] = n;
        while (top > 0) {
            Node* x = stack[--top];
            if (!x->leaf) {
                Node** kids = children(x);
                for (std::size_t k = 0; k < x->count; ++k) {
                    if (kids[k]->refs.release()) {
                        if (top == persistent_detail::release_stack_capacity) {
                            detail::contract_failure("PersistentVector release stack exhausted");
                        }
                        stack[top++] = kids[k];
                    }
                }
            }
            destroy_node(x);
        }
    }

    // Owns one reference to a node while a new version is being built, so
    // that a failure part-way through frees what was built.
    class Owned {
    public:
        Owned() noexcept = default;
        explicit Owned(Node* n) noexcept : node_(n) {}
        Owned(Owned&& other) noexcept : node_(std::exchange(other.node_, nullptr)) {}
        Owned& operator=(Owned&& other) noexcept {
            if (this != &other) {
                release(std::exchange(node_, std::exchange(other.node_, nullptr)));
            }
            return *this;
        }
        Owned(const Owned&) = delete;
        Owned& operator=(const Owned&) = delete;
        ~Owned() { release(node_); }
        Node* get() const noexcept { return node_; }
        Node* take() noexcept { return std::exchange(node_, nullptr); }

    private:
        Node* node_ = nullptr;
    };

    // A leaf of `count` elements, element k copied from gen(k).
    template <class Gen>
    static Node* make_leaf(std::size_t count, Gen&& gen) {
        Node* n = alloc_node(true, count);
        T* items = raw_items(n);
        std::size_t built = 0;
        try {
            for (; built < count; ++built) {
                ::new (static_cast<void*>(items + built)) T(gen(built));
            }
        } catch (...) {
            while (built > 0) {
                --built;
                std::launder(items + built)->~T();
            }
            const std::size_t bytes = node_bytes(true, count);
            n->~Node();
            persistent_detail::free_node(n, bytes);
            throw;
        }
        return n;
    }

    // A copy of branch n with child `index` replaced by `child` (taken).
    static Node* copy_branch_replace(const Node* n, std::size_t index, Owned& child) {
        Node* b = alloc_node(false, n->count);
        Node* const* src = children(n);
        Node** dst = children(b);
        for (std::size_t k = 0; k < n->count; ++k) {
            if (k == index) {
                dst[k] = child.take();
            } else {
                src[k]->refs.retain();
                dst[k] = src[k];
            }
        }
        return b;
    }

    // A copy of branch n with `child` (taken) appended.
    static Node* copy_branch_append(const Node* n, Owned& child) {
        Node* b = alloc_node(false, std::size_t{n->count} + 1);
        Node* const* src = children(n);
        Node** dst = children(b);
        for (std::size_t k = 0; k < n->count; ++k) {
            src[k]->refs.retain();
            dst[k] = src[k];
        }
        dst[n->count] = child.take();
        return b;
    }

    // A copy of the first `count` children of branch n.
    static Node* copy_branch_prefix(const Node* n, std::size_t count) {
        Node* b = alloc_node(false, count);
        Node* const* src = children(n);
        Node** dst = children(b);
        for (std::size_t k = 0; k < count; ++k) {
            src[k]->refs.retain();
            dst[k] = src[k];
        }
        return b;
    }

    // A chain of single-child branches down to a leaf holding value.
    static Owned new_path(unsigned shift, const T& value) {
        if (shift == 0) {
            return Owned(make_leaf(1, [&](std::size_t) -> const T& { return value; }));
        }
        Owned child = new_path(shift - bits_per_level, value);
        Node* b = alloc_node(false, 1);
        children(b)[0] = child.take();
        return Owned(b);
    }

    static Owned set_rec(const Node* n, unsigned shift, std::size_t i, const T& value) {
        if (shift == 0) {
            const T* items = leaf_items(n);
            const std::size_t at = i & mask;
            return Owned(make_leaf(n->count, [&](std::size_t k) -> const T& { return k == at ? value : items[k]; }));
        }
        const std::size_t ci = (i >> shift) & mask;
        Owned child = set_rec(children(n)[ci], shift - bits_per_level, i, value);
        return Owned(copy_branch_replace(n, ci, child));
    }

    static Owned push_rec(const Node* n, unsigned shift, std::size_t i, const T& value) {
        if (shift == 0) {
            const T* items = leaf_items(n);
            const std::size_t old = n->count;
            return Owned(make_leaf(old + 1, [&](std::size_t k) -> const T& { return k < old ? items[k] : value; }));
        }
        const std::size_t ci = (i >> shift) & mask;
        if (ci < n->count) {
            Owned child = push_rec(children(n)[ci], shift - bits_per_level, i, value);
            return Owned(copy_branch_replace(n, ci, child));
        }
        Owned child = new_path(shift - bits_per_level, value);
        return Owned(copy_branch_append(n, child));
    }

    // Removes element i (the last one); an empty Owned means the subtree
    // became empty.
    static Owned pop_rec(const Node* n, unsigned shift, std::size_t i) {
        if (shift == 0) {
            if (n->count == 1) {
                return Owned();
            }
            const T* items = leaf_items(n);
            return Owned(make_leaf(std::size_t{n->count} - 1, [&](std::size_t k) -> const T& { return items[k]; }));
        }
        const std::size_t ci = (i >> shift) & mask;
        Owned child = pop_rec(children(n)[ci], shift - bits_per_level, i);
        if (child.get() == nullptr) {
            if (n->count == 1) {
                return Owned();
            }
            return Owned(copy_branch_prefix(n, std::size_t{n->count} - 1));
        }
        return Owned(copy_branch_replace(n, ci, child));
    }

    static PersistentVector build(std::span<const T> values) {
        if (values.empty()) {
            return PersistentVector();
        }
        // Owned nodes of the level being built and of the level below.
        struct Level {
            std::vector<Node*> nodes;
            ~Level() {
                for (Node* n : nodes) {
                    release(n);
                }
            }
        };
        Level below;
        below.nodes.reserve((values.size() + mask) / branching);
        for (std::size_t base = 0; base < values.size(); base += branching) {
            const std::size_t count = std::min(branching, values.size() - base);
            below.nodes.push_back(nullptr);
            below.nodes.back() = make_leaf(count, [&](std::size_t k) -> const T& { return values[base + k]; });
        }
        unsigned shift = 0;
        while (below.nodes.size() > 1) {
            Level above;
            above.nodes.reserve((below.nodes.size() + mask) / branching);
            for (std::size_t base = 0; base < below.nodes.size(); base += branching) {
                const std::size_t count = std::min(branching, below.nodes.size() - base);
                above.nodes.push_back(nullptr);
                Node* b = alloc_node(false, count);
                for (std::size_t k = 0; k < count; ++k) {
                    children(b)[k] = std::exchange(below.nodes[base + k], nullptr);
                }
                above.nodes.back() = b;
            }
            below.nodes.swap(above.nodes);
            shift += bits_per_level;
        }
        Node* root = std::exchange(below.nodes[0], nullptr);
        return PersistentVector(root, values.size(), shift);
    }

    static bool equal_rec(const Node* a, const Node* b, unsigned shift) noexcept {
        if (a == b) {
            return true;
        }
        if (a->count != b->count) {
            return false;
        }
        if (shift == 0) {
            const T* x = leaf_items(a);
            const T* y = leaf_items(b);
            for (std::size_t k = 0; k < a->count; ++k) {
                if (!(x[k] == y[k])) {
                    return false;
                }
            }
            return true;
        }
        for (std::size_t k = 0; k < a->count; ++k) {
            if (!equal_rec(children(a)[k], children(b)[k], shift - bits_per_level)) {
                return false;
            }
        }
        return true;
    }

    static std::size_t count_rec(const Node* n) noexcept {
        if (n->leaf) {
            return 1;
        }
        std::size_t total = 1;
        for (std::size_t k = 0; k < n->count; ++k) {
            total += count_rec(children(n)[k]);
        }
        return total;
    }

    const Node* leaf_for(std::size_t i) const noexcept {
        const Node* n = root_;
        for (unsigned shift = shift_; shift > 0; shift -= bits_per_level) {
            n = children(n)[(i >> shift) & mask];
        }
        return n;
    }

    template <class F>
    static Result<PersistentVector> guarded(StaticText operation, F&& f) noexcept {
        try {
            return f();
        } catch (const std::bad_alloc&) {
            return fail(persistent_detail::allocation_failure(operation));
        } catch (...) {
            return fail(persistent_detail::element_copy_failure(operation));
        }
    }

    PersistentVector(Node* root, std::size_t size, unsigned shift) noexcept
        : root_(root), size_(size), shift_(shift) {}

    Node* root_ = nullptr;
    std::size_t size_ = 0;
    unsigned shift_ = 0; // bits_per_level × (levels above the leaves)
};

} // namespace jubelle::core
