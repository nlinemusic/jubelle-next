// jubelle-cli: command-line driver of Jubelle Next.
// T-M01-00: prints its version and build description, then exits with 0.
#include "jubelle/cli/version.h"
#include "jubelle/core/placeholder.h"
#include "jubelle/model/placeholder.h"
#include "jubelle/platform/placeholder.h"

#include <cstdio>

int main() {
    std::printf("jubelle-cli %s (%s)\n", jubelle::cli::k_version, jubelle::cli::k_product_name);
    std::printf("build: flavour %s, check level %d, single-thread %s\n", JUBELLE_BUILD_FLAVOUR,
                JUBELLE_CHECK_LEVEL, JUBELLE_SINGLE_THREAD ? "on" : "off");
    std::printf("libraries: %s %s %s\n", jubelle::core::library_name(),
                jubelle::platform::library_name(), jubelle::model::library_name());
    return 0;
}
