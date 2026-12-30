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
  echo "Set up the pinned submodules and VST3 SDK first. See BUILD.md." >&2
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

source "$repo_dir/NeuralAmpModeler/scripts/install-mac-bundle.sh"
install_bundle "$products/PukeAcoustic.vst3" "$plugin_dir/VST3"
install_bundle "$products/PukeAcoustic.component" "$plugin_dir/Components"
