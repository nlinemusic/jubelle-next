// Internal R-63 path preparation; pure Windows namespace conversion is
// compiled on every host so its syntax/length checks can be regression-tested.
#pragma once
#include "jubelle/persistence/backup_organization.h"

namespace jubelle::persistence::detail {
// The input is a fully qualified, lexically normalized, preferred-separator
// Windows path, represented as UTF-16 units on Windows.
BackupOrganizationResult<std::wstring> windows_backup_io_name(std::wstring_view value);
} // namespace jubelle::persistence::detail
