// jubelle_platform placeholder (T-M01-00). Replaced when the library is implemented.
#pragma once

namespace jubelle::platform {

// Returns the library's build-target name; used by the smoke test to prove
// that the library builds and links.
const char* library_name() noexcept;

} // namespace jubelle::platform
