# jubelle_core: fundamental value types (T-M01-01: exact rationals, musical
# time values, IDs, results), deterministic hashing and persistent containers
# (T-M01-02); the placeholder of T-M01-00 is kept for the smoke test.
add_library(jubelle_core STATIC
    placeholder.cpp
    result.cpp
    rational.cpp
    time.cpp
    id.cpp
    hash.cpp
    persistent/persistent_common.cpp
    include/jubelle/core/placeholder.h
    include/jubelle/core/result.h
    include/jubelle/core/rational.h
    include/jubelle/core/time.h
    include/jubelle/core/id.h
    include/jubelle/core/hash.h
    include/jubelle/core/persistent_common.h
    include/jubelle/core/persistent_vector.h
    include/jubelle/core/persistent_map.h)
add_library(jubelle::core ALIAS jubelle_core)
target_include_directories(jubelle_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
jubelle_target_settings(jubelle_core)
