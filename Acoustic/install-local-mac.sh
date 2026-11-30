#!/usr/bin/env bash
set -euo pipefail

if [[ "$(uname -s)" != Darwin ]]; then
  echo "Run this script in macOS Terminal with Xcode and CMake installed." >&2
  exit 1
fi

acoustic_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_dir="$(dirname "$acoustic_dir")"
build_dir="$acoustic_dir/build-local-mac"
products="$build_dir/products"
plugin_dir="$HOME/Library/Audio/Plug-Ins"

if [[ ! -f "$repo_dir/iPlug2/Dependencies/IPlug/VST3_SDK/pluginterfaces/base/funknown.h" ]]; then
  echo "Set up the pinned submodules and VST3 SDK first. See README.md#building." >&2
  exit 1
fi

bash "$repo_dir/NeuralAmpModeler/scripts/apply-iplug2-patches.sh"
cmake -S "$acoustic_dir" -B "$build_dir" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="$(uname -m)"
cmake --build "$build_dir" --config Release --parallel 2

python3 "$acoustic_dir/validate_factory_presets.py" \
  "$products/PukeAcoustic.vst3" "$products/PukeAcoustic.component"
for bundle in PukeAcoustic.vst3 PukeAcoustic.component; do
  codesign --force --sign - "$products/$bundle"
  codesign --verify --strict "$products/$bundle"
done

install_bundle() {
  local bundle="$1" directory="$2"
  local destination="$directory/$bundle" staging
  mkdir -p "$directory"
  staging="$(mktemp -d "$directory/.PukeAcoustic.XXXXXX")"
  (
    trap 'rm -rf -- "$staging/$bundle"; rmdir "$staging" 2>/dev/null || true' EXIT
    ditto "$products/$bundle" "$staging/$bundle"
    codesign --verify --strict "$staging/$bundle"
    if [[ -e "$destination" || -L "$destination" ]]; then
      mv "$destination" "$staging/previous"
    fi
    if ! mv "$staging/$bundle" "$destination"; then
      if [[ -e "$staging/previous" || -L "$staging/previous" ]]; then
        mv "$staging/previous" "$destination"
      fi
      exit 1
    fi
    rm -rf -- "$staging/previous"
  )
  echo "Installed $destination"
}

install_bundle PukeAcoustic.vst3 "$plugin_dir/VST3"
install_bundle PukeAcoustic.component "$plugin_dir/Components"
