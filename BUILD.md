# Building Puke Amp

For plugin usage and the included asset library, see [README.md](README.md).

Puke Amp inherits much of its build system from the original Neural Amp Modeler project.

The build scripts are located in:

- `NeuralAmpModeler/scripts/`

The original GitHub Actions workflows in the Neural Amp Modeler project also serve as useful build references:

- https://github.com/sdatkinson/NeuralAmpModelerPlugin/tree/main/.github/workflows

## Building the plugins

Use **Actions → Build Puke Amp and Acoustic → Run workflow** on GitHub. Download the artifact for your platform. Each platform build includes both VST3 bundles. The macOS ZIP also includes both AUv2 bundles, and the Windows artifact includes a test installer. On Ubuntu 24.04 x86-64, use `Puke-Amp-Plugins-Linux-x86_64`.

### Compiling and testing the VST3 locally on Ubuntu

Use Ubuntu 24.04 x86-64. The graphical editors use X11 (or XWayland when the
DAW uses an X11 window), OpenGL 3.1 or later, and GTK 3 for native dialogs.
Use a Linux VST3 host that provides the X11 VST3 run loop, such as REAPER.

From a Git clone, run the following commands at the repository root.

```sh
sudo apt update
sudo apt install -y build-essential clang cmake dpkg-dev git ninja-build python3 \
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
`NeuralAmpModeler/build-vst3/linux/puke-amp-<version>-linux-x86_64.deb`.

Install both plugins system-wide in `/usr/lib/vst3` and rescan in your DAW.

```sh
sudo apt install ./NeuralAmpModeler/build-vst3/linux/puke-amp-0.2.1-linux-x86_64.deb
```

Use the filename printed by the build script. For a per-user installation, copy
the complete bundles into your VST3 directory instead.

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

### Compiling the VST3 locally on macOS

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
cd Puke-Amp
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

The script installs Puke Amp.vst3 in `~/Library/Audio/Plug-Ins/VST3` for
the current user. Pass `--no-install` to skip installation. Release and
bundle-only builds skip installation automatically.

Restart the DAW or rescan its plugins after installation.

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

### Compiling the VST3 locally on Windows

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

Generated dependencies under `Build/`, local `build-vst3/` output, and macOS
`.DS_Store` metadata are ignored by Git.

## Testing macOS release signing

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

## Publishing a release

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
validates and packages both Ubuntu x86-64 VST3s in a Debian package. The workflow generates
`SHA256SUMS.txt` for all three packages and creates a draft GitHub release.
Windows signing is enabled when a signing certificate is configured.

Expected draft assets are:

```text
Puke-Amp-0.2.1-macOS.pkg
Puke-Amp-0.2.1-Windows-Setup-Unsigned.exe
puke-amp-0.2.1-linux-x86_64.deb
SHA256SUMS.txt
```

Download and test the draft assets, then select **Publish release** on GitHub.
Publishing makes the release visible to GitHub clients and the in-app update
checker. Drafts and prereleases do not trigger a plug-in notification. The
workflow never publishes a release automatically.

See Apple's [custom notarization workflow](https://developer.apple.com/documentation/security/customizing-the-notarization-workflow)
for background on signing, notarization, and stapling.

## Exporting prebuilt assets for Puke's installer

Use the dedicated [installer asset export commands](NeuralAmpModeler/installer/PUKE_INSTALLER_ASSETS.md)
to create release-signed ZIPs and manifests in
`dist/puke-installer-assets/packaging/vendor/puke-amp/`. The macOS export
includes VST3 and AUv2 for both Puke Amp and Puke Amp: Acoustic. On the signing Mac:

```sh
./NeuralAmpModeler/scripts/export-puke-installer-assets.sh --arch universal
```

On Windows, use `NeuralAmpModeler\scripts\export-puke-installer-assets.ps1 -Architecture x64`
from Developer PowerShell with the documented signing credentials configured.
