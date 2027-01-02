#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
${CXX:-c++} -std=c++20 -Wall -Wextra -Wconversion -Werror -pedantic -O2 -fsanitize=undefined -fno-sanitize-recover=all -Isrc/mix_kernel tests/mix_kernel/test.cpp -o "$dir/test"
"$dir/test"
${CXX:-c++} -std=c++20 -Wall -Wextra -Wconversion -Werror -pedantic -O2 -fsanitize=undefined -fno-sanitize-recover=all -Isrc/mix_kernel -Isrc/audio_boundary tests/mix_kernel/quantum.cpp src/audio_boundary/boundary.cpp -o "$dir/quantum"
"$dir/quantum"
${CXX:-c++} -std=c++20 -Wall -Wextra -Wconversion -Werror -pedantic -O2 -fsanitize=undefined -fno-sanitize-recover=all -Isrc/mix_kernel tests/mix_kernel/router.cpp -o "$dir/router"
"$dir/router"
${CXX:-c++} -std=c++20 -Wall -Wextra -Wconversion -Werror -pedantic -O2 -pthread -Isrc/mix_kernel -Isrc/audio_boundary tests/mix_kernel/stress.cpp src/audio_boundary/boundary.cpp -o "$dir/stress"
"$dir/stress"
