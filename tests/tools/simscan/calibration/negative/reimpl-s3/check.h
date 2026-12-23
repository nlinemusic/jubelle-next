// Minimal behaviour-check helper for the re-implementations in this folder.
// Each file has a main() under REIMPL_S3_CHECK that returns the number of
// failed checks; run_checks.sh compiles and runs them all.
#pragma once
#include <cstdio>

namespace reimpl_s3_check {
inline int& failures() {
    static int count = 0;
    return count;
}
}  // namespace reimpl_s3_check

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__,      \
                         __LINE__, #cond);                                   \
            ++reimpl_s3_check::failures();                                   \
        }                                                                    \
    } while (0)

#define CHECK_RESULT() (reimpl_s3_check::failures() == 0 ? 0 : 1)
