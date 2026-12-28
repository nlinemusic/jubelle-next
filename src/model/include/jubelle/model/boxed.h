// jubelle_model: out-of-line values for the object data (T-M01-13; SPEC-001-R-190,
// SPEC-900 PB-113).
//
// The object table stores each object at the size of its kind's data
// (jubelle/model/score.h). Some data types hold a std::variant whose rarely
// used alternatives are much larger than the common ones (an attachment's
// content: a staccato is one byte, a chord symbol several hundred), so every
// value of the type would take the size of the largest alternative. Boxed<T>
// holds such an alternative out of line, and the helpers below read and
// write a variant's alternatives alike whether they are held in place or
// boxed.
//
// Include jubelle/model/organisation.h, which includes this file.
#pragma once

#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>

namespace jubelle::model {

// A value of T held out of line. A value type: copies compare equal by
// value. Copies share one immutable T; writing (mutate) copies it first when
// it is shared (copy on write), so a value shared with a published Score is
// never changed. Converts implicitly from T.
template <class T>
class Boxed {
public:
    Boxed() : value_(std::make_shared<T>()) {}
    Boxed(const T& value) : value_(std::make_shared<T>(value)) {} // NOLINT: implicit by design
    Boxed(T&& value) : value_(std::make_shared<T>(std::move(value))) {} // NOLINT: implicit by design

    const T& get() const noexcept { return *value_; }
    // The value for writing; copied first if another value shares it.
    T& mutate() {
        if (value_.use_count() > 1) {
            value_ = std::make_shared<T>(*value_);
        }
        return *value_;
    }

    friend bool operator==(const Boxed& a, const Boxed& b) {
        return a.value_ == b.value_ || *a.value_ == *b.value_;
    }

private:
    std::shared_ptr<T> value_;
};

// An optional value held out of line: the size of a pointer in its owner
// instead of std::optional<T>'s, for rarely set fields. A value type with
// the parts of std::optional's interface the model uses (has_value, *, ->,
// value, value_or, reset, emplace, assignment from T, std::nullopt and
// std::optional<T>); converts to and compares with std::optional<T>. A copy
// copies the value (only a set value allocates).
template <class T>
class OptionalBox {
public:
    OptionalBox() noexcept = default;
    OptionalBox(std::nullopt_t) noexcept {} // NOLINT: implicit by design
    OptionalBox(const T& value) : value_(std::make_unique<T>(value)) {} // NOLINT: implicit by design
    OptionalBox(T&& value) : value_(std::make_unique<T>(std::move(value))) {} // NOLINT: implicit by design
    OptionalBox(const std::optional<T>& value) // NOLINT: implicit by design
        : value_(value ? std::make_unique<T>(*value) : nullptr) {}
    OptionalBox(const OptionalBox& other) : value_(other ? std::make_unique<T>(*other) : nullptr) {}
    OptionalBox(OptionalBox&&) noexcept = default;
    OptionalBox& operator=(const OptionalBox& other) {
        if (this != &other) {
            value_ = other ? std::make_unique<T>(*other) : nullptr;
        }
        return *this;
    }
    OptionalBox& operator=(OptionalBox&&) noexcept = default;
    OptionalBox& operator=(std::nullopt_t) noexcept {
        value_.reset();
        return *this;
    }
    OptionalBox& operator=(const T& value) {
        value_ = std::make_unique<T>(value);
        return *this;
    }
    OptionalBox& operator=(T&& value) {
        value_ = std::make_unique<T>(std::move(value));
        return *this;
    }
    OptionalBox& operator=(const std::optional<T>& value) {
        value_ = value ? std::make_unique<T>(*value) : nullptr;
        return *this;
    }
    ~OptionalBox() = default;

    bool has_value() const noexcept { return value_ != nullptr; }
    explicit operator bool() const noexcept { return value_ != nullptr; }
    const T& operator*() const noexcept { return *value_; }
    T& operator*() noexcept { return *value_; }
    const T* operator->() const noexcept { return value_.get(); }
    T* operator->() noexcept { return value_.get(); }
    const T& value() const {
        if (!value_) {
            throw std::bad_optional_access();
        }
        return *value_;
    }
    template <class U>
    T value_or(U&& fallback) const {
        return value_ ? *value_ : static_cast<T>(std::forward<U>(fallback));
    }
    void reset() noexcept { value_.reset(); }
    template <class... A>
    T& emplace(A&&... args) {
        value_ = std::make_unique<T>(std::forward<A>(args)...);
        return *value_;
    }
    std::optional<T> to_optional() const { return value_ ? std::optional<T>(*value_) : std::nullopt; }
    operator std::optional<T>() const { return to_optional(); } // NOLINT: implicit by design

    friend bool operator==(const OptionalBox& a, const OptionalBox& b) {
        return a.has_value() == b.has_value() && (!a.has_value() || *a == *b);
    }
    friend bool operator==(const OptionalBox& a, const std::optional<T>& b) {
        return a.has_value() == b.has_value() && (!a.has_value() || *a == *b);
    }
    friend bool operator==(const OptionalBox& a, std::nullopt_t) noexcept { return !a.has_value(); }

private:
    std::unique_ptr<T> value_;
};

namespace detail {
template <class T>
struct unboxed {
    using type = T;
};
template <class T>
struct unboxed<Boxed<T>> {
    using type = T;
};
template <class T>
struct is_optional_box : std::false_type {};
template <class T>
struct is_optional_box<OptionalBox<T>> : std::true_type {};
// The type a field holds as a property value: std::optional<T> for an
// OptionalBox<T>, the field's own type otherwise.
template <class F>
struct field_value {
    using type = F;
};
template <class T>
struct field_value<OptionalBox<T>> {
    using type = std::optional<T>;
};
template <class T>
struct is_boxed : std::false_type {};
template <class T>
struct is_boxed<Boxed<T>> : std::true_type {};
template <class T, class V>
struct holds_in_place;
template <class T, class... U>
struct holds_in_place<T, std::variant<U...>> : std::bool_constant<(std::is_same_v<T, U> || ...)> {};
} // namespace detail

// The value of an alternative, whether held in place or boxed.
template <class T>
const T& unbox(const T& value) noexcept {
    return value;
}
template <class T>
const T& unbox(const Boxed<T>& value) noexcept {
    return value.get();
}

// The value of an alternative for forwarding: a boxed value unboxed (for
// writing through a non-const reference, copied first if shared).
template <class X>
decltype(auto) unbox_forward(X&& x) {
    using D = std::remove_cvref_t<X>;
    if constexpr (!detail::is_boxed<D>::value) {
        return std::forward<X>(x);
    } else if constexpr (std::is_const_v<std::remove_reference_t<X>>) {
        return static_cast<const typename detail::unboxed<D>::type&>(x.get());
    } else if constexpr (std::is_lvalue_reference_v<X>) {
        return static_cast<typename detail::unboxed<D>::type&>(x.mutate());
    } else {
        return static_cast<typename detail::unboxed<D>::type&&>(x.mutate());
    }
}

// The alternative T of a variant (held in place or as Boxed<T>), or nullptr.
// The non-const form copies a shared boxed value first (Boxed::mutate).
template <class T, class V>
const T* alt_if(const V& v) noexcept {
    if constexpr (detail::holds_in_place<T, V>::value) {
        return std::get_if<T>(&v);
    } else {
        const Boxed<T>* b = std::get_if<Boxed<T>>(&v);
        return b == nullptr ? nullptr : &b->get();
    }
}
template <class T, class V>
T* alt_if(V& v) {
    if constexpr (detail::holds_in_place<T, std::remove_const_t<V>>::value) {
        return std::get_if<T>(&v);
    } else {
        Boxed<T>* b = std::get_if<Boxed<T>>(&v);
        return b == nullptr ? nullptr : &b->mutate();
    }
}
template <class T, class V>
bool alt_holds(const V& v) noexcept {
    return alt_if<T>(v) != nullptr;
}
// The alternative T; std::bad_variant_access if the variant holds another.
template <class T, class V>
const T& alt_get(const V& v) {
    if constexpr (detail::holds_in_place<T, V>::value) {
        return std::get<T>(v);
    } else {
        return std::get<Boxed<T>>(v).get();
    }
}
template <class T, class V>
T& alt_get(V& v) {
    if constexpr (detail::holds_in_place<T, std::remove_const_t<V>>::value) {
        return std::get<T>(v);
    } else {
        return std::get<Boxed<T>>(v).mutate();
    }
}
// Calls f(const T&) with the alternative the variant holds, unboxed.
template <class F, class V>
decltype(auto) visit_unboxed(F&& f, const V& v) {
    return std::visit([&f](const auto& x) -> decltype(auto) { return f(unbox(x)); }, v);
}

} // namespace jubelle::model
