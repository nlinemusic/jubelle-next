# jubelle_model: the score data model (SPEC-001). T-M01-06b adds the
# organisation objects (value types, score root, metadata, flows, players,
# instruments, staves, drum kits, tunings) with their primitives and
# invariant checker; the placeholder of T-M01-00 is kept for the smoke test.
add_library(jubelle_model STATIC
    placeholder.cpp
    include/jubelle/model/placeholder.h
    include/jubelle/model/pitch.h
    include/jubelle/model/organisation.h
    include/jubelle/model/references.h
    include/jubelle/model/score.h
    include/jubelle/model/property.h
    include/jubelle/model/primitive.h
    include/jubelle/model/validate.h
    include/jubelle/model/edit.h
    include/jubelle/model/dump.h
    include/jubelle/model/testing.h
    organisation/errors.h
    organisation/score_internal.h
    organisation/pitch.cpp
    organisation/organisation.cpp
    organisation/references.cpp
    organisation/score.cpp
    organisation/property.cpp
    organisation/primitive.cpp
    organisation/validate.cpp
    organisation/edit.cpp
    organisation/dump.cpp
    organisation/testing.cpp)
add_library(jubelle::model ALIAS jubelle_model)
target_include_directories(jubelle_model PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(jubelle_model PUBLIC jubelle::core)
jubelle_target_settings(jubelle_model)
