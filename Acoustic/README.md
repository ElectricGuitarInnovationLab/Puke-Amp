# Puke Amp: Acoustic

IR routing defaults to Parallel, which blends both impulse responses. Series sends A into B when both slots are loaded. B controls output pan and polarity, and Makeup Gain applies once to the chain. With one slot loaded, its own controls apply. Older sessions and presets recall Parallel. Slot A opens with Universal. Each slot has its own capture menu, level (−60 to +12 dB) and pan. Selecting None clears a slot. Two empty slots or IR Bypass pass the input through. Pan applies on stereo outputs. The DAW session stores both library-relative capture names and all nine parameters. Dry/Wet blends the direct input signal with the IR mix, from 0% wet (direct) to 100% wet (IR mix). It defaults to 90% wet. Makeup Gain trims both IR paths from −24 to +24 dB before the dry blend and defaults to +24 dB. The direct signal always bypasses this gain. Sessions and presets saved before Makeup Gain recall at 0 dB to preserve their level. Older saved dry percentages convert to the equivalent wet percentages. Sessions and presets saved before the blend control recall at 100% wet.

## IR library and presets

Each IR menu can load a mono WAV directly into that slot or import a WAV or folder of WAVs into My IR Library. Folder import scans subfolders and copies valid captures into the shared acoustic user library. Both slots can browse these copies. Direct loads reference the source file, so keep that WAV at its original path for recall.

In either slot, open **Piezo→Acoustic Guitar** and select **RF Nylon Classical** for the Flores 500 Classical or **BR-160 Dreadnaught** for the BR-160. The Flores capture filenames start with `RF-Nylon_`. Fingerstyle, Strumming and Universal each have a C414 left/right pair and an M149 center capture. For a stereo pair, choose the matching C414 captures and pan the slots left and right.

Use the Presets menu to open or save an Acoustic `.fxp` file. Files in the default save folder show up in the menu. A preset stores both IR selections and the full mix, including Dry/Wet and Makeup Gain. Imported IRs resolve relative to the acoustic user library.

Choose **Reveal User Presets Folder** from the Presets menu to open the save folder in your file manager. On macOS the folder is `~/Library/Application Support/Puke Amp Acoustic/Presets`. On Ubuntu it is `~/.config/Puke Amp Acoustic/Presets`, or under `$XDG_CONFIG_HOME` if set. On upgrade, Acoustic renames the old `PukeAcoustic` support folder if the new folder does not already exist, keeping presets and imported IRs together.

The **Factory Presets** submenu includes **Acoustic to Electric - Dual Humbuckers**, **Electric to Acoustic - Humbucker Bridge** and **Nylon String Stereo 414s**. It reads from the installed Acoustic bundle. Add portable FXPs under [Models/Instruments/Presets](../Models/Instruments/Presets), using bundled IRs in each populated slot. New files and subfolders are picked up by the next build. Check references from the repository root with `python3 Acoustic/validate_factory_presets.py`. Native packaging also runs this check against each staged Acoustic bundle.

## Parker Fly IRs

Both slots offer captures of the Parker Fly Artist and Parker Fly Stealth. For each guitar, choose the bridge or neck humbucker and a playing style (Fingerstyle, Strumming or Universal).

- **Piezo→Electric Guitar** takes a piezo input and applies the sound of the selected humbucker.
- **Electric Guitar→Piezo** takes a humbucker input and applies the sound of the same guitar’s piezo pickup. We generated these 12 IRs by reversing the two recorded channels in Piezo IR Capture. We used the humbucker channel as the input and the piezo channel as the target. The files are in [Electric-as-Acoustic](../Models/Instruments/ElectricGuitar/Electric-as-Acoustic).

## Piezo IR Capture

We use [Piezo IR Capture](https://github.com/ElectricGuitarInnovationLab/Piezo-IR-Capture) to create the IRs for Puke Amp: Acoustic. [Violet Colwell](https://github.com/WheatleyTheCore) and [Nico](https://github.com/Nikoolaid) created this free, open-source software at [the RATLab](https://theratlab.org). [V.J. Manzo](https://vjmanzo.com) adapted it. The tool draws heavily on the [Piezo Preamp research project](https://github.com/ElectricGuitarInnovationLab/Piezo-IR-Preamp). The RATLab maintains and continues to develop and expand Piezo IR Capture.

Visit the [Puke Studio website](https://puke.studio) for more information.

## Build Acoustic

On macOS, after completing the [dependency setup](../BUILD.md), run
this from the repository root with your DAW closed.

```sh
bash Acoustic/install-local-mac.sh
```

The script builds Acoustic for the architecture of your Terminal session,
ad-hoc signs both bundles, and installs VST3 and AUv2 under
`~/Library/Audio/Plug-Ins`. It replaces any existing per-user Acoustic bundles.

Use the pinned submodules, iPlug2 patches and VST3 SDK described in the [repository build guide](../BUILD.md). Run the following from the repository root with CMake and a native compiler. On Windows use a Visual Studio x64 developer prompt and add `-A x64` to the configure command.

```sh
cmake -S Acoustic -B build-acoustic -DCMAKE_BUILD_TYPE=Release
cmake --build build-acoustic --config Release --parallel 2
```

The bundles are in `build-acoustic/products`. macOS builds PukeAcoustic.vst3 and PukeAcoustic.component (AUv2). Windows builds PukeAcoustic.vst3. Copy the complete bundle to the matching DAW plugin folder. For local testing on macOS, sign the bundles before copying them.

```sh
codesign --force --sign - build-acoustic/products/PukeAcoustic.vst3
codesign --force --sign - build-acoustic/products/PukeAcoustic.component
```

The build copies WAVs recursively from `Models/Instruments`, including its `AcousticGuitar` subdirectory. Preserve relative filenames for recall. Name captures `Guitar_Microphone_PlayingStyle_Position.wav`, with `Left`, `Right` or `Center` for the microphone position during capture. For example, selecting `BR_C414_Strumming_Left.wav` shows guitar BR-160 Dreadnaught, mic C414, strumming style and left mic position. Each selected slot has its own capture details and uses matching artwork from `Models/GUI/mics` (here, `c414.png`). Three-field capture names also work and omit the position. Both editor pages use `Models/GUI/instruments/peararchtop.png`. Settings shows the active captures, signal routing, build information, credits and notices.

On Ubuntu, use the [Linux VST3 build and validation instructions](../BUILD.md#compiling-and-testing-the-vst3-locally-on-ubuntu). For the standalone mixer check on Linux, use the Acoustic CMake commands above and run `ctest --test-dir build-acoustic --output-on-failure`.

## Host checks

Insert the effect on a mono guitar track and confirm Universal loads on first use. Route to stereo, choose a second capture, and pan the slots to opposite sides. Listen while changing captures, clearing either slot, inverting B and toggling bypass. Save and reopen the session with two captures and again with both slots empty. Repeat at 48 and 96 kHz. On macOS, the installed Audio Unit can also be checked using `auval -v aufx PkAc SDAa`.
