# Model tests, attachments (T-M01-06d): hosts, common properties, every
# kind's data and value rules, the attachment invariants, deletion, copy and
# bar-deletion policies, ReplaceItems, the canonical dump.
add_executable(jubelle_model_attachments_tests
    marking_support.h
    attachment_test.cpp
    policy_test.cpp)
target_link_libraries(jubelle_model_attachments_tests PRIVATE jubelle::model Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_model_attachments_tests)
catch_discover_tests(jubelle_model_attachments_tests DISCOVERY_MODE PRE_TEST)
