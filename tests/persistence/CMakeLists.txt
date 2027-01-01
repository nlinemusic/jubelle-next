# Standalone small integrity/metadata contract tests. No new dependencies.
add_executable(jubelle_native_manifest_tests native_manifest_test.cpp)
target_link_libraries(jubelle_native_manifest_tests PRIVATE jubelle::persistence)
jubelle_target_settings(jubelle_native_manifest_tests)
foreach(case sha256 digest canonical metadata damage)
    add_test(NAME "SPEC-010 native manifest ${case}"
        COMMAND jubelle_native_manifest_tests "${case}")
endforeach()

add_executable(jubelle_native_manifest_reader_tests native_manifest_reader_test.cpp)
target_link_libraries(jubelle_native_manifest_reader_tests PRIVATE jubelle::persistence)
jubelle_target_settings(jubelle_native_manifest_reader_tests)
foreach(case roundtrip json_variants bad_json schema limits compatibility damage parts part_damage)
    add_test(NAME "SPEC-010 native manifest reader ${case}"
        COMMAND jubelle_native_manifest_reader_tests "${case}")
endforeach()

add_executable(jubelle_native_archive_tests native_archive_test.cpp)
target_link_libraries(jubelle_native_archive_tests PRIVATE jubelle::persistence)
jubelle_target_settings(jubelle_native_archive_tests)
add_test(NAME "SPEC-010 native archive preflight" COMMAND jubelle_native_archive_tests)

add_executable(jubelle_native_zip_tests native_zip_test.cpp)
target_link_libraries(jubelle_native_zip_tests PRIVATE jubelle::persistence)
jubelle_target_settings(jubelle_native_zip_tests)
foreach(case basic extent zip64 stored deflate verification)
    add_test(NAME "SPEC-010 native raw ZIP ${case}" COMMAND jubelle_native_zip_tests "${case}")
endforeach()

add_executable(jubelle_native_writer_tests native_writer_test.cpp)
target_link_libraries(jubelle_native_writer_tests PRIVATE jubelle::persistence)
jubelle_target_settings(jubelle_native_writer_tests)
add_test(NAME "SPEC-010 native ZIP writer" COMMAND jubelle_native_writer_tests)

add_executable(jubelle_backup_retention_tests backup_retention_test.cpp)
target_link_libraries(jubelle_backup_retention_tests PRIVATE jubelle::persistence)
jubelle_target_settings(jubelle_backup_retention_tests)
add_test(NAME "SPEC-010 T-26 backup rotation" COMMAND jubelle_backup_retention_tests)

add_executable(jubelle_backup_write_tests backup_write_test.cpp)
target_link_libraries(jubelle_backup_write_tests PRIVATE jubelle::persistence)
jubelle_target_settings(jubelle_backup_write_tests)
add_test(NAME "SPEC-010 verified backup publication" COMMAND jubelle_backup_write_tests)

add_executable(jubelle_save_recovery_regression_tests save_recovery_regression_test.cpp)
target_link_libraries(jubelle_save_recovery_regression_tests PRIVATE jubelle::persistence Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_save_recovery_regression_tests)
catch_discover_tests(jubelle_save_recovery_regression_tests DISCOVERY_MODE PRE_TEST)
