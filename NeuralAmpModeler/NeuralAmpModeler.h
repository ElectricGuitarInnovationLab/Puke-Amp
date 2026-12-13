#pragma once

#include "CabinetMixer.h"
#include "../AudioDSPTools/dsp/NoiseGate.h"
#include "../AudioDSPTools/dsp/dsp.h"
#include "../AudioDSPTools/dsp/wav.h"
#include "../AudioDSPTools/dsp/ResamplingContainer/ResamplingContainer.h"
#include "../NeuralAmpModelerCore/NAM/dsp.h"
#include "../NeuralAmpModelerCore/NAM/slimmable.h"

#include "Colors.h"
#include "ToneStack.h"

#include "IPlug_include_in_plug_hdr.h"
#include "ISender.h"

#include <array>
#include <memory>
#include <mutex>


const int kNumPresets = 1;
// Amp and pedal processing is mono up to the cabinet mixer.
constexpr size_t kNumChannelsInternal = 1;
constexpr int kMaxFXSlots = 8;
constexpr int kNumFXParamsPerSlot = 7;

enum EFXSlotParam
{
  kFXEnabledOffset = 0,
  kFXInputOffset,
  kFXOutputOffset,
  kFXEQActiveOffset,
  kFXBassOffset,
  kFXMidOffset,
  kFXTrebleOffset
};

template <int Channels>
class NAMSender : public iplug::IPeakAvgSender<Channels>
{
public:
  NAMSender()
  : iplug::IPeakAvgSender<Channels>(-90.0, true, 5.0f, 1.0f, 300.0f, 500.0f)
  {
  }
};

enum EParams
{
  // These need to be the first ones because I use their indices to place
  // their rects in the GUI.
  kInputLevel = 0,
  kNoiseGateThreshold,
  kToneBass,
  kToneMid,
  kToneTreble,
  kOutputLevel,
  // The rest is fine though.
  kNoiseGateActive,
  kEQActive,
  kIRToggle,
  // Input calibration
  kCalibrateInput,
  kInputCalibrationLevel,
  kOutputMode,
  kSlim,
  // Append-only parameter bank: changing the existing indices breaks old sessions.
  kFXChainEnabled,
  kFXParamBase,
  kMicALevel = kFXParamBase + (kMaxFXSlots * kNumFXParamsPerSlot),
  kMicAPan, kMicBLevel, kMicBPan, kMicBInvert, kNumParams
};

static_assert(kFXParamBase == 14, "Existing plugin parameter indices must remain stable");
static_assert(kMicALevel == 70 && kNumParams == 75, "Update state migration when the parameter count changes");

constexpr int FXParamIndex(const int slot, const EFXSlotParam offset)
{
  return kFXParamBase + (slot * kNumFXParamsPerSlot) + static_cast<int>(offset);
}

const int numKnobs = 6;

enum ECtrlTags
{
  kCtrlTagModelFileBrowser = 0,
  kCtrlTagIRFileBrowser,
  kCtrlTagInputMeter,
  kCtrlTagOutputMeter,
  kCtrlTagSettingsBox,
  kCtrlTagOutputMode,
  kCtrlTagCalibrateInput,
  kCtrlTagInputCalibrationLevel,
  kCtrlTagSlimmableIcon,
  kCtrlTagSlimOverlayBackdrop,
  kCtrlTagSlimKnob,
  kCtrlTagFXButton,
  kCtrlTagFXPage,
  kCtrlTagFXFileBrowser,
  kCtrlTagPresetBrowser,
  kCtrlTagCabinetPage,
  kCtrlTagAmpPage,
  kNumCtrlTags
};

enum EMsgTags
{
  // These tags are used from UI -> DSP
  kMsgTagClearModel = 0,
  kMsgTagClearIR,
  kMsgTagClearFXModel,
  kMsgTagHighlightColor,
  // The following tags are from DSP -> UI
  kMsgTagLoadFailed,
  kMsgTagLoadedModel,
  kMsgTagLoadedIR,
  kNumMsgTags
};

// Get the sample rate of a NAM model.
// Sometimes, the model doesn't know its own sample rate; this wrapper guesses 48k based on the way that most
// people have used NAM in the past.
double GetNAMSampleRate(const std::unique_ptr<nam::DSP>& model)
{
  // Some models are from when we didn't have sample rate in the model.
  // For those, this wraps with the assumption that they're 48k models, which is probably true.
  const double assumedSampleRate = 48000.0;
  const double reportedEncapsulatedSampleRate = model->GetExpectedSampleRate();
  const double encapsulatedSampleRate =
    reportedEncapsulatedSampleRate <= 0.0 ? assumedSampleRate : reportedEncapsulatedSampleRate;
  return encapsulatedSampleRate;
};

class ResamplingNAM : public nam::DSP
{
public:
  // Resampling wrapper around the NAM models
  ResamplingNAM(std::unique_ptr<nam::DSP> encapsulated, const double expected_sample_rate)
  : nam::DSP(encapsulated->NumInputChannels(), encapsulated->NumOutputChannels(), expected_sample_rate)
  , mEncapsulated(std::move(encapsulated))
  , mResampler(GetNAMSampleRate(mEncapsulated))
  {
    // Assign the encapsulated object's processing function  to this object's member so that the resampler can use it:
    auto ProcessBlockFunc = [&](NAM_SAMPLE** input, NAM_SAMPLE** output, int numFrames) {
      mEncapsulated->process(input, output, numFrames);
    };
    mBlockProcessFunc = ProcessBlockFunc;

    // Get the other information from the encapsulated NAM so that we can tell the outside world about what we're
    // holding.
    if (mEncapsulated->HasLoudness())
    {
      SetLoudness(mEncapsulated->GetLoudness());
    }
    if (mEncapsulated->HasInputLevel())
    {
      SetInputLevel(mEncapsulated->GetInputLevel());
    }
    if (mEncapsulated->HasOutputLevel())
    {
      SetOutputLevel(mEncapsulated->GetOutputLevel());
    }

    // NOTE: prewarm samples doesn't mean anything--we can prewarm the encapsulated model as it likes and be good to
    // go.
    // _prewarm_samples = 0;

    // And be ready
    int maxBlockSize = 2048; // Conservative
    Reset(expected_sample_rate, maxBlockSize);
  };

  ~ResamplingNAM() = default;

  void prewarm() override { mEncapsulated->prewarm(); };

  void process(NAM_SAMPLE** input, NAM_SAMPLE** output, const int num_frames) override
  {
    if (num_frames > mMaxExternalBlockSize)
      // We can afford to be careful
      throw std::runtime_error("More frames were provided than the max expected!");

    if (!NeedToResample())
    {
      mEncapsulated->process(input, output, num_frames);
    }
    else
    {
      mResampler.ProcessBlock(input, output, num_frames, mBlockProcessFunc);
    }
  };

  int GetLatency() const { return NeedToResample() ? mResampler.GetLatency() : 0; };

  void Reset(const double sampleRate, const int maxBlockSize) override
  {
    mExpectedSampleRate = sampleRate;
    mMaxExternalBlockSize = maxBlockSize;
    mResampler.Reset(sampleRate, maxBlockSize);

    // Allocations in the encapsulated model (HACK)
    // Stolen some code from the resampler; it'd be nice to have these exposed as methods? :)
    const double mUpRatio = sampleRate / GetEncapsulatedSampleRate();
    const auto maxEncapsulatedBlockSize = static_cast<int>(std::ceil(static_cast<double>(maxBlockSize) / mUpRatio));
    mEncapsulated->ResetAndPrewarm(sampleRate, maxEncapsulatedBlockSize);
  };

  // So that we can let the world know if we're resampling (useful for debugging)
  double GetEncapsulatedSampleRate() const { return GetNAMSampleRate(mEncapsulated); };

  nam::SlimmableModel* GetSlimmableModel() { return dynamic_cast<nam::SlimmableModel*>(mEncapsulated.get()); }
  const nam::SlimmableModel* GetSlimmableModel() const
  {
    return dynamic_cast<const nam::SlimmableModel*>(mEncapsulated.get());
  }

private:
  bool NeedToResample() const { return GetExpectedSampleRate() != GetEncapsulatedSampleRate(); };
  // The encapsulated NAM
  std::unique_ptr<nam::DSP> mEncapsulated;

  // The resampling wrapper
  dsp::ResamplingContainer<NAM_SAMPLE, 1, 12> mResampler;

  // Used to check that we don't get too large a block to process.
  int mMaxExternalBlockSize = 0;

  // This function is defined to conform to the interface expected by the iPlug2 resampler.
  std::function<void(NAM_SAMPLE**, NAM_SAMPLE**, int)> mBlockProcessFunc;
};

struct FXModelSlot
{
  FXModelSlot()
  : toneStack(std::make_unique<dsp::tone_stack::BasicNamToneStack>())
  {
  }

  std::unique_ptr<ResamplingNAM> model;
  std::unique_ptr<ResamplingNAM> stagedModel;
  std::unique_ptr<dsp::tone_stack::AbstractToneStack> toneStack;
  WDL_String path;
  std::atomic<bool> shouldRemove = false;
  bool removing = false;
  double wetMix = 0.0;
};

class NeuralAmpModeler final : public iplug::Plugin
{
public:
  NeuralAmpModeler(const iplug::InstanceInfo& info);
  ~NeuralAmpModeler();

  void ProcessBlock(iplug::sample** inputs, iplug::sample** outputs, int nFrames) override;
  void OnReset() override;
  void OnIdle() override;

  bool SerializeState(iplug::IByteChunk& chunk) const override;
  int UnserializeState(const iplug::IByteChunk& chunk, int startPos) override;
  void OnUIOpen() override;
  bool ConstrainEditorResize(int& width, int& height) const override;
#if defined(OS_MAC) && defined(VST3_API)
  void OnParentWindowResize(int width, int height) override;
  bool EditorResizeFromUI(int width, int height, bool needsPlatformResize) override;
#endif
  bool OnHostRequestingSupportedViewConfiguration(int width, int height) override { return true; }

  void OnParamChange(int paramIdx) override;
  void OnParamChangeUI(int paramIdx, iplug::EParamSource source) override;
  bool OnMessage(int msgTag, int ctrlTag, int dataSize, const void* pData) override;

  std::string StageFXModel(int slot, const WDL_String& modelPath);
  void ClearFXModel(int slot);
  void MoveFXModel(int from, int to);
  const WDL_String& GetFXModelPath(int slot) const;
  nam_cabinet::Mixer::Result SelectCabinet(const nam_cabinet::Mixer::Changes& changes);
  nam_cabinet::Mixer::Paths CabinetPaths() const { return mCabinet.GetPaths(); }
  void SetFXEditorSlot(int slot);
  bool SavePresetFile(const char* filePath, const char* bundledModelsRoot);
  bool LoadPresetFile(const char* filePath, const char* bundledModelsRoot);
  const char* GetLastPresetError() const { return mLastPresetError.Get(); }
  const char* GetCurrentPresetFile() const { return mCurrentDiskPresetPath.Get(); }

private:
  struct UpdateCheckState
  {
    std::mutex mutex;
    std::atomic<bool> resultReady = false;
    std::atomic<bool> notificationClaimed = false;
    std::string version;
    std::string url;
  };

  // Allocates mInputPointers and mOutputPointers
  void _AllocateIOPointers(const size_t nChans);
  // Moves DSP modules from staging area to the main area.
  // Also deletes DSP modules that are flagged for removal.
  // Exists so that we don't try to use a DSP module that's only
  // partially-instantiated.
  void _ApplyDSPStaging();
  // Deallocates mInputPointers and mOutputPointers
  void _DeallocateIOPointers();
  // Fallback that just copies inputs to outputs if mDSP doesn't hold a model.
  void _FallbackDSP(iplug::sample** inputs, iplug::sample** outputs, const size_t numChannels, const size_t numFrames);
  // Sizes based on mInputArray
  size_t _GetBufferNumChannels() const;
  size_t _GetBufferNumFrames() const;
  void _InitToneStack();
  // Loads a NAM model and stores it to mStagedNAM
  // Returns an empty string on success, or an error message on failure.
  void _ClearModel();
  std::string _StageModel(const WDL_String& dspFile);
  std::string _StageFXModel(int slot, const WDL_String& dspFile);
  void _RefreshCabinet();
  bool _HaveModel() const { return this->mModel != nullptr; };
  // Prepare the input & output buffers
  void _PrepareBuffers(const size_t numChannels, const size_t numFrames);
  // Manage pointers
  void _PrepareIOPointers(const size_t nChans);
  // Copy the input buffer to the object, applying input level.
  // :param nChansIn: In from external
  // :param nChansOut: Out to the internal of the DSP routine
  void _ProcessInput(iplug::sample** inputs, const size_t nFrames, const size_t nChansIn, const size_t nChansOut);
  // Copy the output to the output buffer, applying output level.
  // :param nChansOut: Out to external
  void _ProcessOutput(iplug::sample** inputs, iplug::sample** outputs, const size_t nFrames, const size_t nChansOut);
  // Resetting for models and IRs, called by OnReset
  void _ResetModelAndIR(const double sampleRate, const int maxBlockSize);

  void _SetInputGain();
  void _SetOutputGain();
  void _ApplySlimParamToLoadedNAMs();
  void _RefreshFXPage();
  WDL_String _EncodePresetAssetPath(const WDL_String& path) const;
  WDL_String _ResolvePresetAssetPath(const std::string& path) const;
  void _RecordPresetLoadError(const std::string& error);
  void _StartUpdateCheck();
  void _PresentAvailableUpdate();

  // See: Unserialization.cpp
  void _UnserializeApplyConfig(nlohmann::json& config);
  // 0.7.9 and later
  int _UnserializeStateWithKnownVersion(const iplug::IByteChunk& chunk, int startPos);
  // Hopefully 0.7.3-0.7.8, but no gurantees
  int _UnserializeStateWithUnknownVersion(const iplug::IByteChunk& chunk, int startPos);

  // Update all controls that depend on a model
  void _UpdateControlsFromModel();

  // Make sure that the latency is reported correctly.
  void _UpdateLatency();

  // Update level meters
  // Called within ProcessBlock().
  // Assume _ProcessInput() and _ProcessOutput() were run immediately before.
  void _UpdateMeters(iplug::sample** inputPointer, iplug::sample** outputPointer, const size_t nFrames,
                     const size_t nChansIn, const size_t nChansOut);

  // Member data

  // Input arrays to NAM
  std::vector<std::vector<iplug::sample>> mInputArray;
  // Output from NAM
  std::vector<std::vector<iplug::sample>> mOutputArray;
  std::vector<iplug::sample> mFXBufferA;
  std::vector<iplug::sample> mFXBufferB;
  std::vector<iplug::sample> mFXDryBuffer;
  // Pointer versions
  iplug::sample** mInputPointers = nullptr;
  iplug::sample** mOutputPointers = nullptr;

  // Input and output gain
  double mInputGain = 1.0;
  double mOutputGain = 1.0;

  // Noise gates
  dsp::noise_gate::Trigger mNoiseGateTrigger;
  dsp::noise_gate::Gain mNoiseGateGain;
  // The model actually being used:
  std::unique_ptr<ResamplingNAM> mModel;
  nam_cabinet::Mixer mCabinet;
  std::atomic<bool> mCabinetChanged{false};
  // Manages switching what DSP is being used.
  std::unique_ptr<ResamplingNAM> mStagedModel;
  std::array<std::unique_ptr<FXModelSlot>, kMaxFXSlots> mFXSlots;
  // Flags to take away the modules at a safe time.
  std::atomic<bool> mShouldRemoveModel = false;

  std::atomic<bool> mNewModelLoadedInDSP = false;
  std::atomic<bool> mModelCleared = false;
  std::atomic<bool> mFXPageNeedsRefresh = false;
  std::atomic<int> mFXEditorSlot = 0;
  std::atomic<int> mPendingFXMove = -1;

  // Set only while explicitly saving or loading a disk preset from the UI.
  // DAW project state continues to use absolute paths.
  WDL_String mPresetModelsRoot;
  WDL_String mLastPresetError;
  WDL_String mCurrentDiskPresetPath;
  bool mSerializePortablePresetPaths = false;
  bool mLoadingDiskPreset = false;

  std::atomic<bool> mUpdateCheckStarted = false;
  std::shared_ptr<UpdateCheckState> mUpdateCheckState;

  // Tone stack modules
  std::unique_ptr<dsp::tone_stack::AbstractToneStack> mToneStack;

  // Post-IR filters
  struct OutputHighPass : recursive_linear_filter::HighPass
  {
    void Prepare(size_t channels, size_t frames) { _PrepareBuffers(channels, frames); }
  } mHighPass;

  // Path to model's config.json or model.nam
  WDL_String mNAMPath;

  WDL_String mHighLightColor{PluginColors::NAM_THEMECOLOR.ToColorCode()};

  std::unordered_map<std::string, double> mNAMParams = {{"Input", 0.0}, {"Output", 0.0}};

  NAMSender<1> mInputSender;
  NAMSender<2> mOutputSender;
};
