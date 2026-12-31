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
package="puke-amp-${version}-linux-x86_64.deb"
products="${build_dir}/out"
python3 "${repo_dir}/Acoustic/validate_factory_presets.py" "${products}/PukeAcoustic.vst3"
staging="$(mktemp -d)"
trap 'rm -rf "${staging}"' EXIT
root="${staging}/package"
plugins="${root}/usr/lib/vst3"
mkdir -p "${plugins}" "${root}/DEBIAN" "${staging}/debian"
chmod 0755 "${root}" "${root}/DEBIAN"
cp -a "${products}/Puke Amp.vst3" "${products}/PukeAcoustic.vst3" "${plugins}/"

# Resolve runtime dependencies from both binaries against the Ubuntu build image.
build_dir="$(cd "${build_dir}" && pwd)"
cd "${staging}"
cat > debian/control <<EOF
Source: puke-amp
Maintainer: Puke Studio

Package: puke-amp
Architecture: amd64
Description: Puke Amp and Puke Amp: Acoustic VST3 plugins
EOF
dependencies="$(dpkg-shlibdeps -O "${plugins}"/*.vst3/Contents/x86_64-linux/*.so)"
cat > "${root}/DEBIAN/control" <<EOF
Package: puke-amp
Version: ${version}
Architecture: amd64
Maintainer: Puke Studio
Depends: ${dependencies#shlibs:Depends=}
Description: Puke Amp and Puke Amp: Acoustic VST3 plugins
EOF
dpkg-deb --root-owner-group --build "${root}" "${build_dir}/${package}"
printf 'Packaged %s\n' "${build_dir}/${package}"
