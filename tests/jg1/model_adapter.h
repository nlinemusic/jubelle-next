#pragma once

#include "plan.h"
#include "jubelle/model/score.h"

namespace jubelle::jg1 {

// In-memory JG1 reference document, generated through public primitives.
// Test-support code: construction failures are fatal and identify the model error.
// The caller owns an immutable model value; no native files are written.
model::Score generate(Score kind);

} // namespace jubelle::jg1
