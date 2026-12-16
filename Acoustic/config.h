#define PLUG_NAME "Puke Amp: Acoustic"
#define PLUG_MFR "Puke"
// CMake supplies PLUG_VERSION_STR and PLUG_VERSION_HEX from Puke Amp's config.h.
#define PLUG_UNIQUE_ID 'PkAc'
#define PLUG_MFR_ID 'SDAa'
#define PLUG_URL_STR "https://github.com/ElectricGuitarInnovationLab/Puke-Amp"
#define PLUG_EMAIL_STR "spam@me.com"
#define PLUG_COPYRIGHT_STR "Copyright 2026 Puke Amp and contributors"
#define PLUG_CLASS_NAME PukeAcoustic

#define BUNDLE_NAME "PukeAcoustic"
#define BUNDLE_MFR "theRATLAB"
#define BUNDLE_DOMAIN "org"

#define SHARED_RESOURCES_SUBPATH "PukeAcoustic"

#define PLUG_CHANNEL_IO "1-1 1-2"

#define PLUG_LATENCY 0
#define PLUG_TYPE 0
#define PLUG_DOES_MIDI_IN 0
#define PLUG_DOES_MIDI_OUT 0
#define PLUG_DOES_MPE 0
#define PLUG_DOES_STATE_CHUNKS 1
#define PLUG_HAS_UI 1
// Match Puke Amp’s default width while preserving the 16:9 layout.
#define PLUG_WIDTH 1200
#define PLUG_HEIGHT 675
#define ACOUSTIC_LAYOUT_WIDTH 800
#define ACOUSTIC_LAYOUT_HEIGHT 450
#define PLUG_FPS 60
#define PLUG_SHARED_RESOURCES 0
#if defined(__APPLE__) && defined(VST3_API)
#define PLUG_HOST_RESIZE 1
#else
#define PLUG_HOST_RESIZE 0
#endif
#define PLUG_MIN_WIDTH (ACOUSTIC_LAYOUT_WIDTH / 2)
#define PLUG_MIN_HEIGHT (ACOUSTIC_LAYOUT_HEIGHT / 2)
#define PLUG_MAX_WIDTH (ACOUSTIC_LAYOUT_WIDTH * 4)
#define PLUG_MAX_HEIGHT (ACOUSTIC_LAYOUT_HEIGHT * 4)

#define AUV2_ENTRY PukeAcoustic_Entry
#define AUV2_ENTRY_STR "PukeAcoustic_Entry"
#define AUV2_FACTORY PukeAcoustic_Factory
#define AUV2_VIEW_CLASS PukeAcoustic_View
#define AUV2_VIEW_CLASS_STR "PukeAcoustic_View"

#define VST3_SUBCATEGORY "Fx"

#define ROBOTO_FN "Roboto-Regular.ttf"

#define GUITAR_FN "peararchtop.png"
