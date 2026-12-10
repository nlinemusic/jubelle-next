// jubelle_core: an immutable persistent hash map (hash array mapped trie)
// with structural sharing (T-M01-02; SPEC-001-R-182, R-183, R-185;
// SPEC-002-R-25, R-27, R-78, R-116).
//
// Design (from the public literature SPEC-001 §2 cites: the hash array mapped
// trie of Bagwell, "Ideal Hash Trees", 2001, made persistent by path copying,
// Driscoll et al. 1989, Okasaki 1998): each key's 64-bit stable hash
// (jubelle/core/hash.h) is split into 5-bit digits, least significant first.
// A branch node has a 32-bit bitmap of the digits present at its level and a
// packed array with one slot per set bit; a slot holds either one entry
// (key and value) or a child node for the keys that share the digits so far.
// Keys whose 64-bit hashes are identical end in a collision node below the
// thirteenth level, whose entries are kept sorted by key.
//
// Operations return a new map and leave the original unchanged; the new map
// shares every node except the copies along the one changed path, so a copy
// (snapshot) is O(1) and set or erase is O(log32 n) (SPEC-001-R-183).
//
// Canonical shape: a sub-trie holding a single key is always stored as an
// entry slot in its parent (never as a node of its own), and erasure
// contracts nodes accordingly. The shape of a map is therefore a function of
// its key set alone, so iteration order depends only on the keys and their
// stable hashes (and, for full-hash collisions, on key order): never on the
// order of insertions and erasures, on memory addresses, on the platform or
// on the run (SPEC-002-R-115, R-116). The order is "trie order": digits of the
// hash from least significant, then key order within a collision node. It is
// deterministic but not sorted; outputs that need sorted order must sort.
//
// Thread safety and errors: as PersistentVector (jubelle/core/
// persistent_vector.h). Keys need ==, < and a KeyHasher (default
// StableHash<K>); there is no hash for pointers or floating point.
#pragma once

#include "jubelle/core/hash.h"
#include "jubelle/core/persistent_common.h"
#include "jubelle/core/result.h"

#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <new>
#include <type_traits>
#include <utility>

namespace jubelle::core {

template <class K, class V, class Hash = StableHash<K>>
    requires KeyHasher<Hash, K> && requires(const K& a, const K& b) {
        { a == b } -> std::convertible_to<bool>;
        { a < b } -> std::convertible_to<bool>;
    }
class PersistentMap {
    using Entry = std::pair<K, V>;
    static_assert(std::is_copy_constructible_v<Entry>, "entries are copied when paths are copied");
    static_assert(std::is_nothrow_destructible_v<Entry>);
    static_assert(alignof(Entry) <= __STDCPP_DEFAULT_NEW_ALIGNMENT__, "over-aligned entries are not supported");

public:
    using key_type = K;
    using mapped_type = V;
    using value_type = Entry;
    using size_type = std::size_t;
    using hasher = Hash;

    static constexpr unsigned bits_per_level = 5;
    // Branch levels: 13 levels consume all 64 hash bits (the last uses 4).
    static constexpr unsigned branch_levels = 13;

    PersistentMap() noexcept = default;
    PersistentMap(const PersistentMap& other) noexcept : root_(other.root_), size_(other.size_) {
        if (root_ != nullptr) {
            root_->refs.retain();
        }
    }
    PersistentMap(PersistentMap&& other) noexcept
        : root_(std::exchange(other.root_, nullptr)), size_(std::exchange(other.size_, 0)) {}
    PersistentMap& operator=(const PersistentMap& other) noexcept {
        PersistentMap copy(other);
        swap(copy);
        return *this;
    }
    PersistentMap& operator=(PersistentMap&& other) noexcept {
        PersistentMap moved(std::move(other));
        swap(moved);
        return *this;
    }
    ~PersistentMap() { release(root_); }

    void swap(PersistentMap& other) noexcept {
        std::swap(root_, other.root_);
        std::swap(size_, other.size_);
    }

    std::size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }

    // The value stored for key, or nullptr.
    const V* find(const K& key) const noexcept {
        const Node* n = root_;
        if (n == nullptr) {
            return nullptr;
        }
        const HashValue h = Hash{}(key);
        unsigned shift = 0;
        for (;;) {
            if (n->kind == Kind::collision) {
                const Entry* entries = collision_entries(n);
                for (std::size_t k = 0; k < n->count; ++k) {
                    if (entries[k].first == key) {
                        return &entries[k].second;
                    }
                }
                return nullptr;
            }
            const std::uint32_t bit = std::uint32_t{1} << digit(h, shift);
            if ((n->bitmap & bit) == 0) {
                return nullptr;
            }
            const Slot& s = slots(n)[slot_index(n->bitmap, bit)];
            if (s.child == nullptr) {
                const Entry& e = slot_entry(s);
                return e.first == key ? &e.second : nullptr;
            }
            n = s.child;
            shift += bits_per_level;
        }
    }

    bool contains(const K& key) const noexcept { return find(key) != nullptr; }

    // A map in which key maps to value (inserted or replaced).
    [[nodiscard]] Result<PersistentMap> set(const K& key, const V& value) const noexcept {
        return guarded("persistent_map.set", [&] {
            const HashValue h = Hash{}(key);
            if (root_ == nullptr) {
                const std::uint32_t bit = std::uint32_t{1} << digit(h, 0);
                Node* root = make_branch(bit, 1, [&](std::size_t, Slot* dst) { construct_entry(dst, key, value); });
                return PersistentMap(root, 1);
            }
            bool added = false;
            Owned root = insert_rec(root_, 0, h, key, value, added);
            return PersistentMap(root.take(), size_ + (added ? 1u : 0u));
        });
    }

    // A map without key. Erasing an absent key gives a map equal to (and
    // sharing all nodes with) this one.
    [[nodiscard]] Result<PersistentMap> erase(const K& key) const noexcept {
        return guarded("persistent_map.erase", [&] {
            if (root_ == nullptr) {
                return PersistentMap();
            }
            EraseOut out = erase_rec(root_, 0, Hash{}(key), key, true);
            switch (out.kind) {
            case EraseKind::not_found:
                return PersistentMap(*this);
            case EraseKind::empty:
                return PersistentMap();
            case EraseKind::node:
                return PersistentMap(out.node.take(), size_ - 1);
            case EraseKind::single:
                break;
            }
            detail::contract_failure("PersistentMap erase left a single entry at the root");
        });
    }

    // True when both maps are the same version (share their root node).
    bool same_root(const PersistentMap& other) const noexcept { return root_ == other.root_; }

    // Equality of contents. Because the shape is canonical, equal maps have
    // equal shapes, so the comparison walks both tries together and skips
    // shared subtrees.
    friend bool operator==(const PersistentMap& a, const PersistentMap& b) noexcept
        requires requires(const V& x, const V& y) {
            { x == y } -> std::convertible_to<bool>;
        }
    {
        if (a.size_ != b.size_) {
            return false;
        }
        if (a.root_ == b.root_) {
            return true;
        }
        return equal_rec(a.root_, b.root_);
    }

private:
    enum class Kind : std::uint8_t { branch, collision };
    struct Node {
        persistent_detail::RefCount refs;
        std::uint32_t bitmap = 0; // branch: digits present
        std::uint32_t count = 0;  // slots (branch) or entries (collision)
        Kind kind = Kind::branch;
        HashValue hash = 0; // collision: the full hash shared by its keys
    };
    // A branch slot: a child node, or (child == nullptr) one entry.
    struct Slot {
        Node* child;
        alignas(Entry) std::byte storage[sizeof(Entry)];
    };

public:
    class const_iterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = Entry;
        using difference_type = std::ptrdiff_t;
        using pointer = const Entry*;
        using reference = const Entry&;

        const_iterator() noexcept = default;
        reference operator*() const noexcept { return *current_; }
        pointer operator->() const noexcept { return current_; }
        const_iterator& operator++() noexcept {
            ++frames_[depth_ - 1].pos;
            seek();
            return *this;
        }
        const_iterator operator++(int) noexcept {
            const_iterator before = *this;
            ++*this;
            return before;
        }
        friend bool operator==(const const_iterator& a, const const_iterator& b) noexcept {
            return a.current_ == b.current_;
        }

    private:
        friend class PersistentMap;
        struct Frame {
            const Node* node = nullptr;
            std::size_t pos = 0;
        };
        explicit const_iterator(const Node* root) noexcept {
            if (root != nullptr) {
                frames_[0] = Frame{root, 0};
                depth_ = 1;
                seek();
            }
        }
        // Moves to the entry at or after the current position, depth first.
        void seek() noexcept {
            while (depth_ > 0) {
                Frame& f = frames_[depth_ - 1];
                if (f.pos >= f.node->count) {
                    --depth_;
                    if (depth_ > 0) {
                        ++frames_[depth_ - 1].pos;
                    }
                    continue;
                }
                if (f.node->kind == Kind::collision) {
                    current_ = &collision_entries(f.node)[f.pos];
                    return;
                }
                const Slot& s = slots(f.node)[f.pos];
                if (s.child == nullptr) {
                    current_ = &slot_entry(s);
                    return;
                }
                frames_[depth_] = Frame{s.child, 0};
                ++depth_;
            }
            current_ = nullptr;
        }
        std::array<Frame, branch_levels + 2> frames_{};
        std::size_t depth_ = 0;
        const Entry* current_ = nullptr;
    };

    const_iterator begin() const noexcept { return const_iterator(root_); }
    const_iterator end() const noexcept { return const_iterator(); }

    // Diagnostics for tests and benchmarks.
    std::size_t reachable_nodes() const noexcept { return root_ == nullptr ? 0 : count_rec(root_); }
    std::size_t max_depth() const noexcept { return root_ == nullptr ? 0 : depth_rec(root_); }

private:
    static constexpr std::size_t slots_offset = persistent_detail::round_up(sizeof(Node), alignof(Slot));
    static constexpr std::size_t entries_offset = persistent_detail::round_up(sizeof(Node), alignof(Entry));

    static unsigned digit(HashValue h, unsigned shift) noexcept {
        return static_cast<unsigned>((h >> shift) & 31u);
    }
    static std::size_t slot_index(std::uint32_t bitmap, std::uint32_t bit) noexcept {
        return static_cast<std::size_t>(std::popcount(bitmap & (bit - 1u)));
    }
    static Slot* slots(Node* n) noexcept {
        return reinterpret_cast<Slot*>(reinterpret_cast<std::byte*>(n) + slots_offset);
    }
    static const Slot* slots(const Node* n) noexcept {
        return reinterpret_cast<const Slot*>(reinterpret_cast<const std::byte*>(n) + slots_offset);
    }
    static Entry* raw_entries(Node* n) noexcept {
        return reinterpret_cast<Entry*>(reinterpret_cast<std::byte*>(n) + entries_offset);
    }
    static const Entry* collision_entries(const Node* n) noexcept {
        return std::launder(reinterpret_cast<const Entry*>(reinterpret_cast<const std::byte*>(n) + entries_offset));
    }
    static const Entry& slot_entry(const Slot& s) noexcept {
        return *std::launder(reinterpret_cast<const Entry*>(s.storage));
    }
    static Entry& slot_entry_mut(Slot& s) noexcept { return *std::launder(reinterpret_cast<Entry*>(s.storage)); }
    static std::size_t node_bytes(Kind kind, std::size_t count) noexcept {
        return kind == Kind::branch ? slots_offset + count * sizeof(Slot) : entries_offset + count * sizeof(Entry);
    }

    static Node* alloc_node(Kind kind, std::size_t count) {
        void* p = persistent_detail::allocate_node(node_bytes(kind, count));
        Node* n = ::new (p) Node;
        n->kind = kind;
        n->count = static_cast<std::uint32_t>(count);
        return n;
    }
    static void free_storage(Node* n) noexcept {
        const std::size_t bytes = node_bytes(n->kind, n->count);
        n->~Node();
        persistent_detail::free_node(n, bytes);
    }

    // Slot constructors. Each either completes or throws with nothing built.
    static void construct_entry(Slot* dst, const K& key, const V& value) {
        dst->child = nullptr;
        ::new (static_cast<void*>(dst->storage)) Entry(key, value);
    }
    static void construct_entry(Slot* dst, const Entry& e) {
        dst->child = nullptr;
        ::new (static_cast<void*>(dst->storage)) Entry(e);
    }
    static void construct_child(Slot* dst, Node* owned_child) noexcept { dst->child = owned_child; }
    static void construct_copy(Slot* dst, const Slot& src) {
        if (src.child != nullptr) {
            src.child->refs.retain();
            dst->child = src.child;
        } else {
            construct_entry(dst, slot_entry(src));
        }
    }
    // Undoes a slot constructor (used only when building a node fails).
    static void destroy_slot(Slot& s) noexcept {
        if (s.child != nullptr) {
            release(s.child);
        } else {
            slot_entry_mut(s).~Entry();
        }
    }

    // A branch with the given bitmap and `count` slots, slot k built by
    // gen(k, slot). On failure, the slots already built are undone.
    template <class Gen>
    static Node* make_branch(std::uint32_t bitmap, std::size_t count, Gen&& gen) {
        Node* n = alloc_node(Kind::branch, count);
        n->bitmap = bitmap;
        Slot* s = slots(n);
        std::size_t built = 0;
        try {
            for (; built < count; ++built) {
                gen(built, s + built);
            }
        } catch (...) {
            while (built > 0) {
                destroy_slot(s[--built]);
            }
            free_storage(n);
            throw;
        }
        return n;
    }

    // A collision node of `count` entries, entry k copied from gen(k).
    template <class Gen>
    static Node* make_collision(HashValue hash, std::size_t count, Gen&& gen) {
        Node* n = alloc_node(Kind::collision, count);
        n->hash = hash;
        Entry* e = raw_entries(n);
        std::size_t built = 0;
        try {
            for (; built < count; ++built) {
                gen(built, e + built);
            }
        } catch (...) {
            while (built > 0) {
                --built;
                std::launder(e + built)->~Entry();
            }
            free_storage(n);
            throw;
        }
        return n;
    }

    // Frees one node's storage and entries; children are handled by release.
    static void release(Node* n) noexcept {
        if (n == nullptr || !n->refs.release()) {
            return;
        }
        Node* stack[persistent_detail::release_stack_capacity];
        std::size_t top = 0;
        stack[top++] = n;
        while (top > 0) {
            Node* x = stack[--top];
            if (x->kind == Kind::collision) {
                Entry* e = raw_entries(x);
                for (std::size_t k = x->count; k > 0; --k) {
                    std::launder(e + (k - 1))->~Entry();
                }
            } else {
                Slot* s = slots(x);
                for (std::size_t k = 0; k < x->count; ++k) {
                    if (s[k].child != nullptr) {
                        if (s[k].child->refs.release()) {
                            if (top == persistent_detail::release_stack_capacity) {
                                detail::contract_failure("PersistentMap release stack exhausted");
                            }
                            stack[top++] = s[k].child;
                        }
                    } else {
                        slot_entry_mut(s[k]).~Entry();
                    }
                }
            }
            free_storage(x);
        }
    }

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

    // A copy of branch n in which slot `at` is rebuilt by make(slot) and the
    // other slots are shared or copied.
    template <class Make>
    static Node* copy_branch_with(const Node* n, std::size_t at, Make&& make) {
        const Slot* src = slots(n);
        return make_branch(n->bitmap, n->count, [&](std::size_t k, Slot* dst) {
            if (k == at) {
                make(dst);
            } else {
                construct_copy(dst, src[k]);
            }
        });
    }

    // The canonical sub-trie at `shift` for two distinct keys: an existing
    // entry and a new one.
    static Owned merge(const Entry& a, HashValue ha, const K& kb, const V& vb, HashValue hb, unsigned shift) {
        if (shift >= 64) {
            // Identical 64-bit hashes: a collision node, entries in key order.
            const bool a_first = a.first < kb;
            return Owned(make_collision(ha, 2, [&](std::size_t k, Entry* dst) {
                if ((k == 0) == a_first) {
                    ::new (static_cast<void*>(dst)) Entry(a);
                } else {
                    ::new (static_cast<void*>(dst)) Entry(kb, vb);
                }
            }));
        }
        const unsigned da = digit(ha, shift);
        const unsigned db = digit(hb, shift);
        if (da != db) {
            const std::uint32_t bitmap = (std::uint32_t{1} << da) | (std::uint32_t{1} << db);
            const bool a_first = da < db;
            return Owned(make_branch(bitmap, 2, [&](std::size_t k, Slot* dst) {
                if ((k == 0) == a_first) {
                    construct_entry(dst, a);
                } else {
                    construct_entry(dst, kb, vb);
                }
            }));
        }
        Owned child = merge(a, ha, kb, vb, hb, shift + bits_per_level);
        return Owned(make_branch(std::uint32_t{1} << da, 1,
                                 [&](std::size_t, Slot* dst) { construct_child(dst, child.take()); }));
    }

    static Owned insert_rec(const Node* n, unsigned shift, HashValue h, const K& key, const V& value, bool& added) {
        if (n->kind == Kind::collision) {
            const Entry* entries = collision_entries(n);
            std::size_t pos = 0;
            while (pos < n->count && entries[pos].first < key) {
                ++pos;
            }
            if (pos < n->count && entries[pos].first == key) {
                return Owned(make_collision(n->hash, n->count, [&](std::size_t k, Entry* dst) {
                    if (k == pos) {
                        ::new (static_cast<void*>(dst)) Entry(key, value);
                    } else {
                        ::new (static_cast<void*>(dst)) Entry(entries[k]);
                    }
                }));
            }
            added = true;
            return Owned(make_collision(n->hash, std::size_t{n->count} + 1, [&](std::size_t k, Entry* dst) {
                if (k < pos) {
                    ::new (static_cast<void*>(dst)) Entry(entries[k]);
                } else if (k == pos) {
                    ::new (static_cast<void*>(dst)) Entry(key, value);
                } else {
                    ::new (static_cast<void*>(dst)) Entry(entries[k - 1]);
                }
            }));
        }
        const std::uint32_t bit = std::uint32_t{1} << digit(h, shift);
        const std::size_t at = slot_index(n->bitmap, bit);
        const Slot* src = slots(n);
        if ((n->bitmap & bit) == 0) {
            added = true;
            return Owned(make_branch(n->bitmap | bit, std::size_t{n->count} + 1, [&](std::size_t k, Slot* dst) {
                if (k < at) {
                    construct_copy(dst, src[k]);
                } else if (k == at) {
                    construct_entry(dst, key, value);
                } else {
                    construct_copy(dst, src[k - 1]);
                }
            }));
        }
        const Slot& s = src[at];
        if (s.child != nullptr) {
            Owned child = insert_rec(s.child, shift + bits_per_level, h, key, value, added);
            return Owned(copy_branch_with(n, at, [&](Slot* dst) { construct_child(dst, child.take()); }));
        }
        const Entry& e = slot_entry(s);
        if (e.first == key) {
            return Owned(copy_branch_with(n, at, [&](Slot* dst) { construct_entry(dst, key, value); }));
        }
        added = true;
        Owned child = merge(e, Hash{}(e.first), key, value, h, shift + bits_per_level);
        return Owned(copy_branch_with(n, at, [&](Slot* dst) { construct_child(dst, child.take()); }));
    }

    enum class EraseKind { not_found, node, single, empty };
    struct EraseOut {
        EraseKind kind = EraseKind::not_found;
        Owned node;                    // kind == node
        const Entry* single = nullptr; // kind == single: the one entry left, inside the old trie
    };

    static EraseOut erase_rec(const Node* n, unsigned shift, HashValue h, const K& key, bool is_root) {
        EraseOut out;
        if (n->kind == Kind::collision) {
            const Entry* entries = collision_entries(n);
            std::size_t pos = n->count;
            for (std::size_t k = 0; k < n->count; ++k) {
                if (entries[k].first == key) {
                    pos = k;
                    break;
                }
            }
            if (pos == n->count) {
                return out;
            }
            if (n->count == 2) {
                out.kind = EraseKind::single;
                out.single = &entries[1 - pos];
                return out;
            }
            out.kind = EraseKind::node;
            out.node = Owned(make_collision(n->hash, std::size_t{n->count} - 1, [&](std::size_t k, Entry* dst) {
                ::new (static_cast<void*>(dst)) Entry(entries[k < pos ? k : k + 1]);
            }));
            return out;
        }
        const std::uint32_t bit = std::uint32_t{1} << digit(h, shift);
        if ((n->bitmap & bit) == 0) {
            return out;
        }
        const std::size_t at = slot_index(n->bitmap, bit);
        const Slot* src = slots(n);
        const Slot& s = src[at];
        if (s.child != nullptr) {
            EraseOut sub = erase_rec(s.child, shift + bits_per_level, h, key, false);
            switch (sub.kind) {
            case EraseKind::not_found:
                return out;
            case EraseKind::node:
                out.kind = EraseKind::node;
                out.node = Owned(copy_branch_with(n, at, [&](Slot* dst) { construct_child(dst, sub.node.take()); }));
                return out;
            case EraseKind::single:
                if (!is_root && n->count == 1) {
                    return sub; // this node would hold one entry: contract it too
                }
                out.kind = EraseKind::node;
                out.node = Owned(copy_branch_with(n, at, [&](Slot* dst) { construct_entry(dst, *sub.single); }));
                return out;
            case EraseKind::empty:
                break;
            }
            detail::contract_failure("PersistentMap: a non-root node became empty");
        }
        if (!(slot_entry(s).first == key)) {
            return out;
        }
        if (n->count == 1) {
            // Only the root can hold a single entry.
            out.kind = EraseKind::empty;
            return out;
        }
        if (!is_root && n->count == 2 && src[1 - at].child == nullptr) {
            out.kind = EraseKind::single;
            out.single = &slot_entry(src[1 - at]);
            return out;
        }
        out.kind = EraseKind::node;
        out.node = Owned(make_branch(n->bitmap & ~bit, std::size_t{n->count} - 1, [&](std::size_t k, Slot* dst) {
            construct_copy(dst, src[k < at ? k : k + 1]);
        }));
        return out;
    }

    static bool equal_rec(const Node* a, const Node* b) noexcept {
        if (a == b) {
            return true;
        }
        if (a->kind != b->kind || a->count != b->count) {
            return false;
        }
        if (a->kind == Kind::collision) {
            const Entry* x = collision_entries(a);
            const Entry* y = collision_entries(b);
            for (std::size_t k = 0; k < a->count; ++k) {
                if (!(x[k].first == y[k].first) || !(x[k].second == y[k].second)) {
                    return false;
                }
            }
            return true;
        }
        if (a->bitmap != b->bitmap) {
            return false;
        }
        const Slot* x = slots(a);
        const Slot* y = slots(b);
        for (std::size_t k = 0; k < a->count; ++k) {
            if ((x[k].child == nullptr) != (y[k].child == nullptr)) {
                return false;
            }
            if (x[k].child != nullptr) {
                if (!equal_rec(x[k].child, y[k].child)) {
                    return false;
                }
            } else {
                const Entry& ex = slot_entry(x[k]);
                const Entry& ey = slot_entry(y[k]);
                if (!(ex.first == ey.first) || !(ex.second == ey.second)) {
                    return false;
                }
            }
        }
        return true;
    }

    static std::size_t count_rec(const Node* n) noexcept {
        std::size_t total = 1;
        if (n->kind == Kind::branch) {
            for (std::size_t k = 0; k < n->count; ++k) {
                if (slots(n)[k].child != nullptr) {
                    total += count_rec(slots(n)[k].child);
                }
            }
        }
        return total;
    }

    static std::size_t depth_rec(const Node* n) noexcept {
        std::size_t deepest = 0;
        if (n->kind == Kind::branch) {
            for (std::size_t k = 0; k < n->count; ++k) {
                if (slots(n)[k].child != nullptr) {
                    const std::size_t d = depth_rec(slots(n)[k].child);
                    deepest = d > deepest ? d : deepest;
                }
            }
        }
        return deepest + 1;
    }

    template <class F>
    static Result<PersistentMap> guarded(StaticText operation, F&& f) noexcept {
        try {
            return f();
        } catch (const std::bad_alloc&) {
            return fail(persistent_detail::allocation_failure(operation));
        } catch (...) {
            return fail(persistent_detail::element_copy_failure(operation));
        }
    }

    PersistentMap(Node* root, std::size_t size) noexcept : root_(root), size_(size) {}

    Node* root_ = nullptr;
    std::size_t size_ = 0;
};

} // namespace jubelle::core
