# Puke Amp

**Puke Amp** is an open-source guitar amplifier modeling plugin and asset library developed by [the RATLab](http://theratlab.org) as part of [Puke Studio](http://puke.studio) and adapted from the [Neural Amp Modeler](https://github.com/sdatkinson/neural-amp-modeler) project by Steven Atkinson. Puke Amp has substantially diverged from the upstream codebase, and is now an independent repository.

The Puke Amp VST/AU plugin can be downloaded from the Releases section of this repository. It is also bundled with the installation of [Puke](https://github.com/the-RAT-Lab/Puke), an open-source programming language for creating audio effects, synthesis, and more. For more information about Puke and Puke Amp, visit the [Puke Studio website](https://puke.studio).

IRs of cabinets were captured in the RATLab using [Wavearts IR Capture](https://wavearts.com), and IRs of acoustic instruments were captured using our own [Piezo IR Capture](https://github.com/ElectricGuitarInnovationLab/Piezo-IR-Capture). 

[Puke Amp: Acoustic](Acoustic/README.md) shares the dual IR mixer and ships alongside Puke Amp in the macOS and Windows installers. Please see the [Puke Amp: Acoustic README](Acoustic/README.md) for specific information related to Puke Amp: Acoustic. 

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

## Building

See [BUILD.md](BUILD.md) for dependency setup, source builds, testing, packaging, and publishing releases.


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

## Trademark Notice

The included .nam models and impulse responses were independently created by the RATLab from recordings of physical amplifiers and speaker cabinets. References to amplifier and speaker model names are provided solely to identify the equipment used during profiling and do not imply endorsement, affiliation, or sponsorship by their respective manufacturers.

Puke Amp, the RATLab, and the Puke Studio project are not affiliated with, endorsed by, sponsored by, or associated with any amplifier, speaker, or equipment manufacturer.

All trademarks, trade names, and product names are the property of their respective owners.
