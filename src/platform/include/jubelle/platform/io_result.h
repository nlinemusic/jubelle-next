// jubelle_platform: error and result types of the platform interface.
// Failure categories follow SPEC-010-R-45 (messages are chosen by the caller).
// [confirm] SPEC-002-R-76: the platform layer uses its own small result type
// because jubelle_core's error registry has no platform codes yet and this task
// does not own src/core. A later task maps IoError to core::Error.
#pragma once

#include <cstdint>
#include <optional>
#include <utility>

namespace jubelle::platform {

enum class IoErrc : std::uint8_t {
    not_found,          // file or folder does not exist
    already_exists,
    permission_denied,  // read-only folder / no permission (R-45)
    disk_full,          // R-45
    busy,               // sharing violation: another program holds the file (R-44)
    volume_gone,        // folder or drive unreachable (R-45)
    path_too_long,      // R-45 / SPEC-010 5.15
    invalid_name,       // R-45 / SPEC-010 5.15
    not_supported,      // operation not available here (e.g. flush on this volume)
    contract_violation, // called from a context that must not do this (SPEC-002-R-06)
    io_error,           // anything else
};

struct IoError {
    IoErrc code = IoErrc::io_error;
    int os_error = 0; // errno or GetLastError() value, for logs only
};

// Success or an IoError.
class [[nodiscard]] IoStatus {
public:
    IoStatus() = default;
    IoStatus(IoError e) : error_(e), failed_(true) {}
    static IoStatus ok() { return IoStatus(); }
    bool has_value() const noexcept { return !failed_; }
    explicit operator bool() const noexcept { return !failed_; }
    const IoError& error() const noexcept { return error_; }

private:
    IoError error_{};
    bool failed_ = false;
};

// A value or an IoError.
template <class T>
class [[nodiscard]] IoResult {
public:
    IoResult(T v) : value_(std::move(v)) {}
    IoResult(IoError e) : error_(e) {}
    bool has_value() const noexcept { return value_.has_value(); }
    explicit operator bool() const noexcept { return value_.has_value(); }
    T& value() & { return *value_; }
    const T& value() const& { return *value_; }
    T&& value() && { return std::move(*value_); }
    const IoError& error() const noexcept { return error_; }

private:
    std::optional<T> value_;
    IoError error_{};
};

} // namespace jubelle::platform
