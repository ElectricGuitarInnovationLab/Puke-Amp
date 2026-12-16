#!/usr/bin/env bash
set -euo pipefail

amp_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
repo_dir="$(dirname "${amp_dir}")"
build_dir="${PUKE_LINUX_BUILD_DIR:-${amp_dir}/build-vst3/linux}"
jobs="${CMAKE_BUILD_PARALLEL_LEVEL:-2}"

# The pinned AudioDSPTools resampler has a type alias that requires Clang.
CC="${CC:-clang}" CXX="${CXX:-clang++}" \
  cmake -S "${amp_dir}/projects/linux" -B "${build_dir}" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "${build_dir}" --parallel "${jobs}" --target PukeAmpVST3 AcousticVST3 validator
ctest --test-dir "${build_dir}" --output-on-failure

version="$(sed -n 's/^#define PLUG_VERSION_STR "\([^"]*\)"/\1/p' "${amp_dir}/config.h")"
archive="Puke-Amp-${version}-Linux-x86_64.zip"
products="${build_dir}/out"
python3 "${repo_dir}/Acoustic/validate_factory_presets.py" "${products}/PukeAcoustic.vst3"
(
  cd "${products}"
  cmake -E tar cf "../${archive}" --format=zip "Puke Amp.vst3" PukeAcoustic.vst3
)
printf 'Packaged %s\n' "${build_dir}/${archive}"
