# SPEC-010 native archives, integrity checks and verified backup publication.
add_library(jubelle_persistence STATIC
    backup_organization.cpp
    backup_path_internal.h
    include/jubelle/persistence/backup_organization.h
    backup_write.cpp
    include/jubelle/persistence/backup_write.h
    backup_retention.cpp
    include/jubelle/persistence/backup_retention.h
    native_blobs.cpp
    image_internal.h
    include/jubelle/persistence/native_blobs.h
    native_archive.cpp
    native_verification.cpp
    native_zip.cpp
    native_writer.cpp
    deflate_internal.h
    include/jubelle/persistence/native_archive.h
    native_manifest.cpp
    native_manifest_reader.cpp
    manifest_internal.h
    sha256.cpp
    sha256_internal.h
    include/jubelle/persistence/native_manifest.h)
add_library(jubelle::persistence ALIAS jubelle_persistence)
target_include_directories(jubelle_persistence PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(jubelle_persistence PUBLIC jubelle::core jubelle::platform)
jubelle_target_settings(jubelle_persistence)
