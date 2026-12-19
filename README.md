# Puke Amp

**Puke Amp** is an open-source guitar amplifier modeling plugin and asset library developed by [the RATLab](http://theratlab.org) as part of [Puke Studio](http://puke.studio) and adapted from the [Neural Amp Modeler](https://github.com/sdatkinson/neural-amp-modeler) project by Steven Atkinson. Puke Amp has substantially diverged from the upstream codebase, and is now an independent repository.

The Puke Amp VST/AU plugin can be downloaded from the Releases section of this repository. It is also bundled with the installation of [Puke](https://github.com/the-RAT-Lab/Puke), an open-source programming language for creating audio effects, synthesis, and more. For more information about Puke and Puke Amp, visit the [Puke Studio website](https://puke.studio).

IRs of cabinets were captured in the RATLab using [Wavearts IR Capture](https://wavearts.com), and IRs of acoustic instruments were captured using our own [Piezo IR Capture](https://github.com/the-RAT-Lab/Piezo-IR-Capture). 

This repository contains:

- The Puke Amp plugin source and build configuration based on **iPlug2**.
- A collection of `.nam` amplifier models (in `Models/Amp`)
- A collection of `.nam` pedal models (in `Models/FX`)
- A collection of `.wav` impulse responses (IRs) (in `Models/IR`)
- Factory `.fxp` presets (in `Models/Presets`)
- Supporting assets and documentation developed as part of the **Puke Studio** project.

The included amplifier models and impulse responses were created by the RATLab and are intended for research, education, and music production.

> **Licensing**
>
> - The **Puke Amp software** is licensed under the GNU Affero General Public License v3.0 (AGPLv3). See `LICENSE`.
> - Portions of this project are derived from **Neural Amp Modeler**, which is licensed under the MIT License. See `THIRD_PARTY.md`.
> - The included `.nam` models, `.wav` impulse responses, and other audio assets are licensed separately under **CC BY 4.0**. See [ASSETS_LICENSE.md](ASSETS_LICENSE.md) for the asset terms and attribution guidance.

See [CONTRIBUTING.md](CONTRIBUTING.md) for contribution instructions and [TRADEMARK.md](TRADEMARK.md) for Puke Amp branding guidelines.

## Pedal FX chain

Use **Import File…** or **Import Folder…** in the pedal menu to add your own `.nam` captures to **My Library**. Click **Pedals** in the plugin header to open the FX-chain screen. The chain supports up to eight ordered slots before the main amp model and IR. Each slot has bypass, input and output trim, and an independent three-band EQ. Pedal model CPU/Quality is fixed at `1.0`.

The arrow buttons move the selected pedal in the chain, and **Pedal enabled** toggles its bypass. Purple pedal icons indicate loaded slots; the outlined slot is selected. Pedal paths, order, bypass states, trims, and EQ settings are included in DAW state and `.fxp` presets.

## Cabinet and microphone placement

Click **Cabinet + mics...** to choose a speaker. Select Mic A or Mic B, choose a
microphone and angle, then drag its capsule to a recorded position. Release to load
the IR. Both mics feed the output in parallel with independent levels and pans.
Mic B starts off and has a polarity switch for blending captures.

Rightward movement changes distance from the speaker center, and downward movement
changes distance from the grille. The Orange PPC112 / Vintage 30 library offers
Royer 121 front/back, Sennheiser e609, Sennheiser MD421-II, and Shure SM57 captures
at 0, 1, 2, and 5 inches. The Mesa Boogie Thiele 1x12 / Celestion C90 offers
the same positions for the Shure SM57 and Sennheiser e609. Both cabinets also
offer Neumann TLM 103 and SM57 room captures.
The Sovtek 1x15 pairs its original unlabeled 15-inch speaker with an AKG D112
or Shure SM57 at 0, 2, 3, and 6 inches from center and 0, 1, 2, and 5 inches
from the grille.
The PRS 2x12 with Celestion Vintage 30s offers Royer 121 front/back and Shure SM57
captures at 0, 1, 2, and 5 inches on both axes.
All four cabinets offer straight and 45° measured captures.

For Orange and Thiele room captures, use **Inside booth** or **Outside booth**
below the graphic to select the room position for the active mic. Each row can also use a custom WAV from **IR library / import...**.
See [the cabinet library guide](Models/CABINET_LIBRARY.md) for the filename rules,
graphics alignment, and how to extend the JSON catalog with new cabinets and mics.

## Importing amps, pedals, and IRs

The amp, pedal, and cabinet IR menus show **Included** assets alongside **My Library**.
Choose **Import File…** for a single file or **Import Folder…** for a collection.
Imports copy files into your user library and leave the originals untouched. Folder
imports preserve the selected folder and its subfolders. Amp and pedal menus accept
`.nam` models; the IR menu accepts mono `.wav` files supported by the plugin.
Import a model from the menu where you want it to appear.

Imports run in the background and validate each file before adding it. A completion
message reports imported files, skipped extensions, and errors. Duplicate names get
numbered suffixes rather than overwriting existing files. Importing does not change
the currently playing sound; select an imported item from the menu to load it.

The library is shared by plugin instances and the standalone app, persists across
restarts, and is separate from installed assets:

- macOS: `~/Library/Application Support/Puke Amp/Library`
- Windows: `%LOCALAPPDATA%\Puke Amp\Library`

Each library contains `Amps`, `Pedals`, and `IRs` folders. **Reveal Library Folder**
opens the current category for organization or backup. Menus refresh when opened;
**Refresh** also rescans them. The existing file-open icon still lets you audition
an external file without copying it into the library.

DAW sessions and presets store library-relative asset references. To move to another
computer, copy the library into that computer's user-library location as well as
copying your sessions/presets. Moving or deleting individual library assets can break
saved references. Linked external collections are not part of this initial release.

## Presets

The preset browser in the plug-in header combines three locations:

- Factory presets shipped in `Models/Presets`
- User presets saved by the plug-in
- Additional folders selected with **Add Preset Folder...** in the preset menu

The save and open icons sit on either side of the preset name. Saving defaults to
the user preset folder. Opening or saving a preset elsewhere adds its containing
folder to the menu, and imported folder locations persist across plug-in instances.
The menu is rescanned whenever it opens and supports subfolders.

User presets are stored by default in:

- macOS: `~/Library/Application Support/Puke Amp/Presets`
- Windows: `%LOCALAPPDATA%\Puke Amp\Presets`

Factory presets use portable references for amp, pedal, and IR files beneath the
bundled `Models` directory. User-library assets use library-relative references;
other external assets retain their absolute paths. Puke Amp
also remaps missing bundled paths from older `.fxp` files when their `Models/...`
suffix matches an asset in the current installation.

## Building

Puke Amp inherits much of its build system from the original Neural Amp Modeler project.

The build scripts are located in:

- `NeuralAmpModeler/scripts/`

The original GitHub Actions workflows in the Neural Amp Modeler project also serve as useful build references:

- https://github.com/sdatkinson/NeuralAmpModelerPlugin/tree/main/.github/workflows

[Puke Amp: Acoustic](Acoustic/README.md) shares the dual IR mixer and ships alongside Puke Amp in the macOS and Windows installers.

### Building the plugins

Use **Actions → Build Puke Amp and Acoustic → Run workflow** on GitHub. Download the artifact for your platform. Each ZIP includes both VST3 bundles. The macOS ZIP also includes both AUv2 bundles, and the Windows artifact includes a test installer. On Ubuntu 24.04 x86-64, use `Puke-Amp-Plugins-Linux-x86_64`.

#### Compiling and testing the VST3 locally on Ubuntu

Use Ubuntu 24.04 x86-64. The graphical editors use X11 (or XWayland when the
DAW uses an X11 window), OpenGL 3.1 or later, and GTK 3 for native dialogs.
Use a Linux VST3 host that provides the X11 VST3 run loop, such as REAPER.

From a Git clone, run the following commands at the repository root.

```sh
sudo apt update
sudo apt install -y build-essential clang cmake git ninja-build python3 \
  libgl-dev libglx-dev libx11-dev libx11-xcb-dev libxcb1-dev

if apt-cache show libgtk-3-0t64 >/dev/null 2>&1; then
  sudo apt install -y libgtk-3-0t64
else
  sudo apt install -y libgtk-3-0
fi

if ! dpkg --compare-versions "$(cmake --version | awk 'NR == 1 { print $3 }')" ge 3.25; then
  sudo apt install -y python3-pip
  python3 -m pip install --user 'cmake>=3.25'
  export PATH="$HOME/.local/bin:$PATH"
fi

cmake --version
git config --global --add safe.directory "$(pwd)"
git submodule update --init --recursive
bash NeuralAmpModeler/scripts/make-vst3-linux.sh
```

The first build fetches the pinned Linux iPlug2 revision and Steinberg VST3 SDK.
The script builds both bundles, runs Steinberg's command-line validator on
each bundle, checks Acoustic's packaged factory presets, and creates
`NeuralAmpModeler/build-vst3/linux/Puke-Amp-<version>-Linux-x86_64.zip`.

To try the plugins in a DAW, copy the complete bundles into your per-user
VST3 directory and rescan.

```sh
mkdir -p "$HOME/.vst3"
cp -a "NeuralAmpModeler/build-vst3/linux/out/Puke Amp.vst3" \
  NeuralAmpModeler/build-vst3/linux/out/PukeAcoustic.vst3 "$HOME/.vst3/"
```

Insert both effects on guitar tracks and open their editors. In Puke Amp,
recall a factory preset and check an amp, pedal, and cabinet selection. In
Acoustic, check the default Universal IR, recall a factory preset, and try
both IR slots. Play audio, save and reopen the DAW session, and check that
the selected captures and settings recall in both plugins.

#### Compiling the VST3 locally on macOS

Requirements:

- A Mac running a supported version of macOS.
- Xcode and its command-line tools.
- Git, including submodule support.
- A clone of this repository. A source ZIP does not contain Git submodule metadata.

Run all build commands in the macOS Terminal application. A prompt that starts
with something like `root@container:/workspaces/...` is a Linux container and
cannot access Xcode on the Mac. Confirm that the shell is running directly on
macOS:

```sh
uname -s
```

The output must be:

```text
Darwin
```

If you have not cloned the repository yet, clone it with all submodules:

```sh
git clone --recursive https://github.com/ElectricGuitarInnovationLab/Puke-Amp.git
cd NeuralAmpModelerPlugin
```

If you already cloned it with Git, do not clone it again. Change to the existing
repository root and initialize any missing submodules:

```sh
cd "/path/to/Puke-Amp"
git submodule update --init --recursive
```

If you originally downloaded a source ZIP, make a recursive Git clone instead.

Verify that Xcode is available:

```sh
xcodebuild -version
xcode-select -p
```

If `xcodebuild` is not found and Xcode is installed at
`/Applications/Xcode.app`, select it and complete its first-launch setup:

```sh
sudo xcode-select --switch /Applications/Xcode.app/Contents/Developer
sudo xcodebuild -license accept
sudo xcodebuild -runFirstLaunch
```

From the repository root, download the VST3 SDK and iPlug2 prebuilt libraries.
The SDK downloader must run from its own directory because it invokes helper
scripts using relative paths:

```sh
(cd iPlug2/Dependencies/IPlug && ./download-iplug-sdks.sh)
(cd iPlug2/Dependencies && ./download-prebuilt-libs.sh)
```

These dependency commands normally need to be run only once. Then, from the repository root, compile,
ad-hoc sign, and package both plug-ins in VST3 and AUv2 formats:

```sh
./NeuralAmpModeler/scripts/make-vst3-mac.sh
```


To locally build Puke Amp Acoustic only:

```sh
bash Acoustic/install-local-mac.sh
```

Successful builds produce:

```text
NeuralAmpModeler/build-vst3/mac/products/Puke Amp.vst3
NeuralAmpModeler/build-vst3/mac/products/Puke Amp.component
NeuralAmpModeler/build-vst3/mac/acoustic/products/PukeAcoustic.vst3
NeuralAmpModeler/build-vst3/mac/acoustic/products/PukeAcoustic.component
NeuralAmpModeler/build-vst3/mac/Puke-Amp-<version>-macOS.zip
```

The `.vst3` path is a plugin bundle, even though Finder displays it like a
single file. To install it for the current user:

```sh
mkdir -p "$HOME/Library/Audio/Plug-Ins/VST3"
ditto "NeuralAmpModeler/build-vst3/mac/products/Puke Amp.vst3" \
  "$HOME/Library/Audio/Plug-Ins/VST3/Puke Amp.vst3"
```

Restart the DAW or rescan its plugins after installation.

#### Testing macOS release signing

The release workflow can exercise the complete macOS signing path without
creating a tag or GitHub release. The required Apple certificates,
notarization key, and GitHub Actions secrets are documented in
[`NeuralAmpModeler/installer/README.md`](NeuralAmpModeler/installer/README.md).

After the workflow and secrets are present on the default branch:

1. Open **Actions → Release Puke Amp → Run workflow** on GitHub.
2. Leave **Also build the Windows installer** unchecked for a macOS-only run, or check it to test signing on both platforms.
3. Run the workflow and wait for **Build signed macOS installer** to finish.
4. Download the `release-macos` workflow artifact and, if selected, `release-windows`.

The test signs all three macOS bundles with Developer ID Application, signs the combined installer, submits it to Apple with `notarytool`, and staples and verifies the result. Artifacts from this run are available in GitHub Actions.

Verify the downloaded package on a Mac if desired:

```sh
pkgutil --check-signature "Puke-Amp-0.1.0-macOS.pkg"
spctl --assess --type install --verbose=4 "Puke-Amp-0.1.0-macOS.pkg"
xcrun stapler validate "Puke-Amp-0.1.0-macOS.pkg"
```

#### Publishing a release

This command can be used to increment the version and publish a release:

   ```sh
   ./NeuralAmpModeler/scripts/prepare-release.sh 0.3.1
   ```


Releases are initiated by version tags. For example, to publish version `0.2.12`:

1. Update the product version in `NeuralAmpModeler/config.h`:

   ```c
   #define PLUG_VERSION_HEX 0x0000020C
   #define PLUG_VERSION_STR "0.2.12"
   ```

   Do not change `STATE_VERSION_STR` unless the serialized plugin-state format
   changes.

2. Update the changelog or other release notes, then commit and push:

   ```sh
   git add NeuralAmpModeler/config.h NeuralAmpModeler/installer/changelog.txt
   git commit -m "Prepare release 0.2.12"
   git push
   ```

3. Create and push an annotated tag matching `PLUG_VERSION_STR` exactly:

   ```sh
   git tag -a v0.2.12 -m "Puke Amp 0.2.12"
   git push origin v0.2.12
   ```

The **Release Puke Amp** workflow validates the tag, builds both plugins,
signs and notarizes the macOS package, builds the Windows installer, and
validates and packages both Ubuntu x86-64 VST3s in a ZIP. The workflow generates
`SHA256SUMS.txt` for all three packages and creates a draft GitHub release.
Windows signing is enabled when a signing certificate is configured.

Expected draft assets are:

```text
Puke-Amp-0.2.1-macOS.pkg
Puke-Amp-0.2.1-Windows-Setup-Unsigned.exe
Puke-Amp-0.2.1-Linux-x86_64.zip
SHA256SUMS.txt
```

Download and test the draft assets, then select **Publish release** on GitHub.
Publishing makes the release visible to GitHub clients and the in-app update
checker. Drafts and prereleases do not trigger a plug-in notification. The
workflow never publishes a release automatically.

See Apple's [custom notarization workflow](https://developer.apple.com/documentation/security/customizing-the-notarization-workflow)
for background on signing, notarization, and stapling.

To update and rebuild later:

```sh
git pull
git submodule update --init --recursive
./NeuralAmpModeler/scripts/make-vst3-mac.sh
```

If the build reports that the VST3 SDK is missing, rerun the two dependency
download commands above. If it reports `xcodebuild was not found`, make sure the
command is running in macOS Terminal rather than a container and repeat the
`xcode-select` setup. For other Xcode failures, read the first `error:` above
`BUILD FAILED`; exit code 65 is Xcode's general build-failure code.

Generated dependencies under `Build/`, local `build-vst3/` output, and macOS
`.DS_Store` metadata are ignored by Git.

For local Windows builds, first download the iPlug2 dependencies from Git Bash:

```sh
(cd iPlug2/Dependencies/IPlug && ./download-iplug-sdks.sh)
(cd iPlug2/Dependencies && ./download-prebuilt-libs.sh)
```

Install [Inno Setup 6](https://jrsoftware.org/isinfo.php), then run this from a
Visual Studio Developer Command Prompt:

```bat
NeuralAmpModeler\scripts\make-vst3-win.bat
```

The 64-bit build, distributable ZIP, and Windows installer are written to:

```text
NeuralAmpModeler\build-vst3\windows\Puke Amp.vst3
NeuralAmpModeler\build-vst3\windows\PukeAcoustic.vst3
NeuralAmpModeler\build-vst3\windows\Puke-Amp-0.1.0-Windows-Unsigned.zip
NeuralAmpModeler\build-vst3\windows\Puke-Amp-0.1.0-Windows-Setup-Unsigned.exe
```

Run the installer as an administrator to install both VST3 bundles in
`C:\Program Files\Common Files\VST3`. The installer adds one Windows
uninstall entry. Restart the DAW or rescan its plugins after installation.

Local builds without signing credentials produce an `-Unsigned` installer for
development. With Windows signing credentials, the script signs both VST3
binaries and the installer.


## Trademark Notice

The included .nam models and impulse responses were independently created by the RATLab from recordings of physical amplifiers and speaker cabinets. References to amplifier and speaker model names are provided solely to identify the equipment used during profiling and do not imply endorsement, affiliation, or sponsorship by their respective manufacturers.

Puke Amp, the RATLab, and the Puke Studio project are not affiliated with, endorsed by, sponsored by, or associated with any amplifier, speaker, or equipment manufacturer.

All trademarks, trade names, and product names are the property of their respective owners.

### Exporting prebuilt assets for Puke's installer

Use the dedicated [installer asset export commands](NeuralAmpModeler/installer/PUKE_INSTALLER_ASSETS.md)
to create release-signed ZIPs and manifests in
`dist/puke-installer-assets/packaging/vendor/puke-amp/`. The macOS export
includes VST3 and AUv2 for both Puke Amp and Puke Amp: Acoustic. On the signing Mac:

```sh
./NeuralAmpModeler/scripts/export-puke-installer-assets.sh --arch universal
```

On Windows, use `NeuralAmpModeler\scripts\export-puke-installer-assets.ps1 -Architecture x64`
from Developer PowerShell with the documented signing credentials configured.
