add_library(jubelle_wav_pcm STATIC encoder.cpp include/jubelle/wav_pcm/encoder.h)
add_library(jubelle::wav_pcm ALIAS jubelle_wav_pcm)
target_include_directories(jubelle_wav_pcm PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
jubelle_target_settings(jubelle_wav_pcm)
