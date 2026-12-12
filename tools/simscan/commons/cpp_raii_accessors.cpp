// CF-002 boilerplate, R-76 (c): RAII and accessors
#pragma once

#include <atomic>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace name {

// R01 getters by value, by reference and boolean
class Widget {
public:
    Widget() = default;
    explicit Widget(std::string name) : name_(std::move(name)) {}
    Widget(std::string name, int id, bool enabled) : name_(std::move(name)), id_(id), enabled_(enabled) {}

    const std::string& name() const { return name_; }
    std::string& name() { return name_; }
    int id() const { return id_; }
    bool isEnabled() const { return enabled_; }
    bool hasName() const { return !name_.empty(); }

    void setName(const std::string& name) { name_ = name; }
    void setName(std::string&& name) { name_ = std::move(name); }
    void setId(int id) { id_ = id; }
    void setEnabled(bool enabled) { enabled_ = enabled; }

    const std::string& getName() const { return name_; }
    int getId() const { return id_; }

    [[nodiscard]] bool empty() const noexcept { return name_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return name_.size(); }

private:
    std::string name_;
    int id_ = 0;
    bool enabled_ = false;
};

// R02 setter that reports whether anything changed
inline bool r02(int& field, int value)
{
    if (field == value) {
        return false;
    }
    field = value;
    return true;
}

// R03 non-copyable, movable class
class Handle {
public:
    Handle() = default;
    ~Handle() = default;
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    Handle(Handle&&) = default;
    Handle& operator=(Handle&&) = default;
};

// R04 move constructor and assignment with std::exchange
class Owner {
public:
    explicit Owner(int* ptr) : ptr_(ptr) {}
    ~Owner() { delete ptr_; }
    Owner(Owner&& other) noexcept : ptr_(std::exchange(other.ptr_, nullptr)) {}
    Owner& operator=(Owner&& other) noexcept
    {
        if (this != &other) {
            delete ptr_;
            ptr_ = std::exchange(other.ptr_, nullptr);
        }
        return *this;
    }
    Owner(const Owner&) = delete;
    Owner& operator=(const Owner&) = delete;

private:
    int* ptr_ = nullptr;
};

// R05 copy-and-swap assignment
class Holder {
public:
    Holder() = default;
    Holder(const Holder& other) : items_(other.items_) {}
    Holder& operator=(Holder other)
    {
        std::swap(items_, other.items_);
        return *this;
    }

private:
    std::vector<int> items_;
};

// R06 interface with virtual destructor
class Base {
public:
    virtual ~Base() = default;
    virtual void run() = 0;
    virtual int count() const = 0;
    virtual std::string name() const { return {}; }

protected:
    Base() = default;
};

// R07 derived class overriding methods
class Derived final : public Base {
public:
    void run() override {}
    int count() const override { return 0; }
    std::string name() const override { return "derived"; }
};

// R08 pimpl with unique_ptr and forward declaration
class Facade {
public:
    Facade();
    ~Facade();
    Facade(Facade&&) noexcept;
    Facade& operator=(Facade&&) noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

struct Facade::Impl {
    int value = 0;
};

Facade::Facade() : impl_(std::make_unique<Impl>()) {}
Facade::~Facade() = default;
Facade::Facade(Facade&&) noexcept = default;
Facade& Facade::operator=(Facade&&) noexcept = default;

// R09 function-local static singleton
class Registry {
public:
    static Registry& instance()
    {
        static Registry registry;
        return registry;
    }

private:
    Registry() = default;
};

// R10 scope guard running a function on exit
class ScopeExit {
public:
    explicit ScopeExit(std::function<void()> fn) : fn_(std::move(fn)) {}
    ~ScopeExit()
    {
        if (fn_) {
            fn_();
        }
    }
    void release() { fn_ = nullptr; }
    ScopeExit(const ScopeExit&) = delete;
    ScopeExit& operator=(const ScopeExit&) = delete;

private:
    std::function<void()> fn_;
};

// R11 mutex-guarded accessors with lock_guard
class Counter {
public:
    void add(int n)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        value_ += n;
    }
    int get() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return value_;
    }
    void reset()
    {
        std::scoped_lock lock(mutex_);
        value_ = 0;
    }

private:
    mutable std::mutex mutex_;
    int value_ = 0;
};

// R12 atomic counter and flag
class Stats {
public:
    void hit() { hits_.fetch_add(1, std::memory_order_relaxed); }
    int hits() const { return hits_.load(); }
    void stop() { stopped_.store(true); }
    bool stopped() const { return stopped_.load(); }

private:
    std::atomic<int> hits_{0};
    std::atomic<bool> stopped_{false};
};

// R13 shared_ptr ownership and weak_ptr lock
inline int r13(const std::weak_ptr<int>& weak)
{
    if (auto strong = weak.lock()) {
        return *strong;
    }
    auto made = std::make_shared<int>(1);
    std::weak_ptr<int> observer = made;
    return observer.expired() ? 0 : *made;
}

// R14 unique_ptr creation, reset and release
inline int r14()
{
    auto ptr = std::make_unique<int>(1);
    std::unique_ptr<int[]> array(new int[4]());
    int value = *ptr + array[0];
    ptr.reset();
    ptr.reset(new int(2));
    delete ptr.release();
    return value;
}

// R15 explicit operator bool and validity check
class Result {
public:
    explicit operator bool() const { return ok_; }
    bool ok() const { return ok_; }
    bool isValid() const { return ok_ && code_ == 0; }

private:
    bool ok_ = false;
    int code_ = 0;
};

// R16 optional return with has_value
inline std::optional<int> r16(const std::vector<int>& items, std::size_t index)
{
    if (index >= items.size()) {
        return std::nullopt;
    }
    return items[index];
}

inline int q16(const std::optional<int>& value)
{
    if (value.has_value()) {
        return *value;
    }
    if (value) {
        return value.value();
    }
    return value.value_or(0);
}

// R17 builder methods returning this by reference
class Options {
public:
    Options& width(int w)
    {
        width_ = w;
        return *this;
    }
    Options& height(int h)
    {
        height_ = h;
        return *this;
    }

private:
    int width_ = 0;
    int height_ = 0;
};

// R18 observer list of callbacks
class Signal {
public:
    using Callback = std::function<void(int)>;
    void connect(Callback cb) { callbacks_.push_back(std::move(cb)); }
    void emit(int value) const
    {
        for (const auto& cb : callbacks_) {
            cb(value);
        }
    }
    void clear() { callbacks_.clear(); }

private:
    std::vector<Callback> callbacks_;
};

// R19 enable_shared_from_this pattern
class Session : public std::enable_shared_from_this<Session> {
public:
    std::shared_ptr<Session> self() { return shared_from_this(); }
};

// R20 static factory returning unique_ptr
class Shape {
public:
    static std::unique_ptr<Shape> create() { return std::unique_ptr<Shape>(new Shape()); }
    virtual ~Shape() = default;

private:
    Shape() = default;
};

// R21 lazy initialisation on first access
class Cache {
public:
    const std::vector<int>& data()
    {
        if (!loaded_) {
            data_ = load();
            loaded_ = true;
        }
        return data_;
    }

private:
    static std::vector<int> load() { return {}; }
    bool loaded_ = false;
    std::vector<int> data_;
};

// R22 struct with default member initialisers
struct Config {
    int width = 0;
    int height = 0;
    double scale = 1.0;
    bool visible = true;
    std::string title;
};

// R23 constants in a namespace and constexpr
namespace limits {
constexpr int kMax = 100;
constexpr int kMin = 0;
constexpr double kPi = 3.14159265358979323846;
inline constexpr std::size_t kNone = static_cast<std::size_t>(-1);
} // namespace limits

// R24 template class with typed accessors
template <typename T>
class Box {
public:
    Box() = default;
    explicit Box(T value) : value_(std::move(value)) {}
    const T& get() const { return value_; }
    T& get() { return value_; }
    void set(T value) { value_ = std::move(value); }

private:
    T value_{};
};

// R25 using aliases for common types
using Ids = std::vector<int>;
using Names = std::vector<std::string>;
using Ptr = std::shared_ptr<Widget>;

} // namespace name
