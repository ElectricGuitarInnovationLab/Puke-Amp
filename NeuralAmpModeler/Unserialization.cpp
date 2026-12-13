// Unserialization
//
// This plugin is used in important places, so we need to be considerate when
// attempting to unserialize. If the project was last saved with a legacy
// version, then we need it to "update" to the current version is as
// reasonable a way as possible.
//
// In order to handle older versions, the pattern is:
// 1. Implement unserialization for every version into a version-specific
//    struct (Let's use our friend nlohmann::json. Why not?)
// 2. Implement an "update" from each struct to the next one.
// 3. Implement assigning the data contained in the current struct to the
//    current plugin configuration.
//
// This way, a constant amount of effort is required every time the
// serialization changes instead of having to implement a current
// unserialization for each past version.

// Add new unserialization versions to the top, then add logic to the class method at the bottom.

// Boilerplate

void NeuralAmpModeler::_UnserializeApplyConfig(nlohmann::json& config)
{
  auto getParamByName = [&](std::string& name) {
    // Could use a map but eh
    for (int i = 0; i < kNumParams; i++)
    {
      iplug::IParam* param = GetParam(i);
      if (strcmp(param->GetName(), name.c_str()) == 0)
      {
        return param;
      }
    }
    // else
    return (iplug::IParam*)nullptr;
  };
  // Loading a legacy preset over a dual-mic preset must reset all five parameters.
  if (!config.contains("IRPathB"))
    for (int i = kMicALevel; i < kNumParams; ++i)
      config[GetParam(i)->GetName()] = 0.;
  TRACE
  ENTER_PARAMS_MUTEX
  for (auto it = config.begin(); it != config.end(); ++it)
  {
    std::string name = it.key();
    iplug::IParam* pParam = getParamByName(name);
    if (pParam != nullptr)
    {
      pParam->Set(*it);
      iplug::Trace(TRACELOC, "%s %f", pParam->GetName(), pParam->Value());
    }
    else
    {
      iplug::Trace(TRACELOC, "%s NOT-FOUND", name.c_str());
    }
  }
  OnParamReset(iplug::EParamSource::kPresetRecall);
  LEAVE_PARAMS_MUTEX

  const auto ampPath = _ResolvePresetAssetPath(static_cast<std::string>(config["NAMPath"]));

  for (int slot = 0; slot < kMaxFXSlots; ++slot)
  {
    mFXSlots[slot]->shouldRemove = true;
    mFXSlots[slot]->path.Set("");
  }
  if (config.contains("FXPaths"))
  {
    const auto& paths = config["FXPaths"];
    for (int slot = 0; slot < kMaxFXSlots && slot < static_cast<int>(paths.size()); ++slot)
    {
      const std::string path = paths[slot];
      if (!path.empty())
      {
        const auto resolvedPath = _ResolvePresetAssetPath(path);
        const auto error = _StageFXModel(slot, resolvedPath);
        if (!error.empty())
          _RecordPresetLoadError("Pedal slot " + std::to_string(slot + 1) + ": " + error);
      }
    }
  }

  if (ampPath.GetLength())
  {
    const auto error = _StageModel(ampPath);
    if (!error.empty())
      _RecordPresetLoadError("Amp model: " + error);
  }
  else
  {
    _ClearModel();
    SendControlMsgFromDelegate(kCtrlTagModelFileBrowser, kMsgTagClearModel);
  }
  nam_cabinet::Mixer::Changes paths{
    _ResolvePresetAssetPath(config.at("IRPath").get<std::string>()).Get(),
    _ResolvePresetAssetPath(config.value("IRPathB", std::string{})).Get()
  };
  for (;;)
  {
    const auto result = SelectCabinet(paths);
    if (result.status == nam_cabinet::Mixer::Status::SUCCESS) break;
    _RecordPresetLoadError(std::string("Cabinet mic ") + (result.slot ? "B" : "A")
                           + " could not be loaded: " + *paths[result.slot]);
    // Keep this slot's last playable recording and apply the valid slot (including legacy B off).
    paths[result.slot] = std::nullopt;
  }
}

// Unserialize NAM Path, IR path, then named keys
int _UnserializePathsAndExpectedKeys(const iplug::IByteChunk& chunk, int startPos, nlohmann::json& config,
                                     std::vector<std::string>& paramNames)
{
  int pos = startPos;
  WDL_String path;
  pos = chunk.GetStr(path, pos);
  config["NAMPath"] = std::string(path.Get());
  pos = chunk.GetStr(path, pos);
  config["IRPath"] = std::string(path.Get());

  for (auto it = paramNames.begin(); it != paramNames.end(); ++it)
  {
    double v = 0.0;
    pos = chunk.Get(&v, pos);
    config[*it] = v;
  }
  return pos;
}

void _RenameKeys(nlohmann::json& j, std::unordered_map<std::string, std::string> newNames)
{
  // Assumes no aliasing!
  for (auto it = newNames.begin(); it != newNames.end(); ++it)
  {
    j[it->second] = j[it->first];
    j.erase(it->first);
  }
}

// v0.7.16

std::vector<std::string> _GetParamNamesFrom_0_7_16()
{
  std::vector<std::string> names{"Input", "Threshold", "Bass", "Middle", "Treble", "Output",
                                 "NoiseGateActive", "ToneStack", "IRToggle", "CalibrateInput",
                                 "InputCalibrationLevel", "OutputMode", "Slim", "FX Chain Enabled"};
  for (int slot = 0; slot < kMaxFXSlots; ++slot)
  {
    const std::string prefix = "FX " + std::to_string(slot + 1) + " ";
    names.push_back(prefix + "Enabled");
    names.push_back(prefix + "Input");
    names.push_back(prefix + "Output");
    names.push_back(prefix + "EQ Enabled");
    names.push_back(prefix + "Bass");
    names.push_back(prefix + "Middle");
    names.push_back(prefix + "Treble");
  }
  return names;
}

int _ReadConfigWithFXSlots(const iplug::IByteChunk& chunk, int startPos, nlohmann::json& config, bool dualMic)
{
  int pos = startPos;
  WDL_String path;
  pos = chunk.GetStr(path, pos);
  if (pos < 0) return -1;
  config["NAMPath"] = std::string(path.Get());
  pos = chunk.GetStr(path, pos);
  if (pos < 0) return -1;
  config["IRPath"] = std::string(path.Get());
  if (dualMic)
  {
    pos = chunk.GetStr(path, pos);
    if (pos < 0) return -1;
    config["IRPathB"] = std::string(path.Get());
  }
  config["FXPaths"] = nlohmann::json::array();
  for (int slot = 0; slot < kMaxFXSlots; ++slot)
  {
    pos = chunk.GetStr(path, pos);
    if (pos < 0) return -1;
    config["FXPaths"].push_back(std::string(path.Get()));
  }

  auto names = _GetParamNamesFrom_0_7_16();
  if (dualMic) names.insert(names.end(), {"Mic A Level", "Mic A Pan", "Mic B Level", "Mic B Pan", "Mic B Invert"});
  for (const auto& name : names)
  {
    double value = 0.0;
    pos = chunk.Get(&value, pos);
    if (pos < 0) return -1;
    config[name] = value;
  }
  return pos;
}

// v0.7.14

void _UpdateConfigFrom_0_7_14(nlohmann::json& config)
{
  config["FXPaths"] = nlohmann::json::array();
  for (int slot = 0; slot < kMaxFXSlots; ++slot)
    config["FXPaths"].push_back("");
  config["FX Chain Enabled"] = 1.0;
  const auto names = _GetParamNamesFrom_0_7_16();
  for (size_t index = 14; index < names.size(); ++index)
  {
    const int offset = static_cast<int>((index - 14) % kNumFXParamsPerSlot);
    config[names[index]] = (offset == kFXBassOffset || offset == kFXMidOffset || offset == kFXTrebleOffset) ? 5.0 :
                           (offset == kFXInputOffset || offset == kFXOutputOffset) ? 0.0 : 1.0;
  }
}

int _GetConfigFrom_0_7_14(const iplug::IByteChunk& chunk, int startPos, nlohmann::json& config)
{
  std::vector<std::string> paramNames{"Input",
                                      "Threshold",
                                      "Bass",
                                      "Middle",
                                      "Treble",
                                      "Output",
                                      "NoiseGateActive",
                                      "ToneStack",
                                      "IRToggle",
                                      "CalibrateInput",
                                      "InputCalibrationLevel",
                                      "OutputMode",
                                      "Slim"};

  int pos = _UnserializePathsAndExpectedKeys(chunk, startPos, config, paramNames);
  _UpdateConfigFrom_0_7_14(config);
  return pos;
}

// v0.7.12

void _UpdateConfigFrom_0_7_12(nlohmann::json& config)
{
  config["Slim"] = 1.0;
  _UpdateConfigFrom_0_7_14(config);
}

int _GetConfigFrom_0_7_12(const iplug::IByteChunk& chunk, int startPos, nlohmann::json& config)
{
  std::vector<std::string> paramNames{"Input",
                                      "Threshold",
                                      "Bass",
                                      "Middle",
                                      "Treble",
                                      "Output",
                                      "NoiseGateActive",
                                      "ToneStack",
                                      "IRToggle",
                                      "CalibrateInput",
                                      "InputCalibrationLevel",
                                      "OutputMode"};

  int pos = _UnserializePathsAndExpectedKeys(chunk, startPos, config, paramNames);
  // Then update:
  _UpdateConfigFrom_0_7_12(config);
  return pos;
}

// 0.7.10

void _UpdateConfigFrom_0_7_10(nlohmann::json& config)
{
  // Note: "OutNorm" is Bool-like in v0.7.10, but "OutputMode" is enum.
  // This works because 0 is "Raw" (cf OutNorm false) and 1 is "Calibrated" (cf OutNorm true).
  std::unordered_map<std::string, std::string> newNames{{"OutNorm", "OutputMode"}};
  _RenameKeys(config, newNames);
  // There are new parameters. If they're not included, then 0.7.12 is ok, but future ones might not be.
  config[kCalibrateInputParamName] = (double)kDefaultCalibrateInput;
  config[kInputCalibrationLevelParamName] = kDefaultInputCalibrationLevel;
  _UpdateConfigFrom_0_7_12(config);
}

int _GetConfigFrom_0_7_10(const iplug::IByteChunk& chunk, int startPos, nlohmann::json& config)
{
  std::vector<std::string> paramNames{
    "Input", "Threshold", "Bass", "Middle", "Treble", "Output", "NoiseGateActive", "ToneStack", "OutNorm", "IRToggle"};
  int pos = _UnserializePathsAndExpectedKeys(chunk, startPos, config, paramNames);
  // Then update:
  _UpdateConfigFrom_0_7_10(config);
  return pos;
}

// Earlier than 0.7.10 (Assumed to be 0.7.3-0.7.9)

void _UpdateConfigFrom_Earlier(nlohmann::json& config)
{
  std::unordered_map<std::string, std::string> newNames{{"Gate", "Threshold"}};
  _RenameKeys(config, newNames);
  _UpdateConfigFrom_0_7_10(config);
}

int _GetConfigFrom_Earlier(const iplug::IByteChunk& chunk, int startPos, nlohmann::json& config)
{
  std::vector<std::string> paramNames{
    "Input", "Gate", "Bass", "Middle", "Treble", "Output", "NoiseGateActive", "ToneStack", "OutNorm", "IRToggle"};

  int pos = _UnserializePathsAndExpectedKeys(chunk, startPos, config, paramNames);
  // Then update:
  _UpdateConfigFrom_Earlier(config);
  return pos;
}

//==============================================================================

class _Version
{
public:
  _Version(const int major, const int minor, const int patch)
  : mMajor(major)
  , mMinor(minor)
  , mPatch(patch) {};
  _Version(const std::string& versionStr)
  {
    std::istringstream stream(versionStr);
    std::string token;
    std::vector<int> parts;

    // Split the string by "."
    while (std::getline(stream, token, '.'))
    {
      parts.push_back(std::stoi(token)); // Convert to int and store
    }

    // Check if we have exactly 3 parts
    if (parts.size() != 3)
    {
      throw std::invalid_argument("Input string does not contain exactly 3 segments separated by '.'");
    }

    // Assign the parts to the provided int variables
    mMajor = parts[0];
    mMinor = parts[1];
    mPatch = parts[2];
  };

  bool operator>=(const _Version& other) const
  {
    // Compare on major version:
    if (GetMajor() > other.GetMajor())
    {
      return true;
    }
    if (GetMajor() < other.GetMajor())
    {
      return false;
    }
    // Compare on minor
    if (GetMinor() > other.GetMinor())
    {
      return true;
    }
    if (GetMinor() < other.GetMinor())
    {
      return false;
    }
    // Compare on patch
    return GetPatch() >= other.GetPatch();
  };

  int GetMajor() const { return mMajor; };
  int GetMinor() const { return mMinor; };
  int GetPatch() const { return mPatch; };

private:
  int mMajor;
  int mMinor;
  int mPatch;
};

int NeuralAmpModeler::_UnserializeStateWithKnownVersion(const iplug::IByteChunk& chunk, int startPos)
{
  // We already got through the header before calling this.
  int pos = startPos;

  // Get the version
  WDL_String wVersion;
  pos = chunk.GetStr(wVersion, pos);
  std::string versionStr(wVersion.Get());
  _Version version(versionStr);
  // Act accordingly
  nlohmann::json config;
  if (version >= _Version(0, 7, 16))
  {
    // 0.7.17 added portable path resolution. 0.7.18 added the second path and mix parameters.
    pos = _ReadConfigWithFXSlots(chunk, pos, config, version >= _Version(0, 7, 18));
  }
  else if (version >= _Version(0, 7, 14))
  {
    pos = _GetConfigFrom_0_7_14(chunk, pos, config);
  }
  else if (version >= _Version(0, 7, 12))
  {
    pos = _GetConfigFrom_0_7_12(chunk, pos, config);
  }
  else if (version >= _Version(0, 7, 10))
  {
    pos = _GetConfigFrom_0_7_10(chunk, pos, config);
  }
  else if (version >= _Version(0, 7, 9))
  {
    pos = _GetConfigFrom_Earlier(chunk, pos, config);
  }
  else
  {
    // You shouldn't be here...
    assert(false);
  }
  if (pos >= 0)
    _UnserializeApplyConfig(config);
  else
    _RecordPresetLoadError("The preset state is incomplete.");
  return pos;
}

int NeuralAmpModeler::_UnserializeStateWithUnknownVersion(const iplug::IByteChunk& chunk, int startPos)
{
  nlohmann::json config;
  int pos = _GetConfigFrom_Earlier(chunk, startPos, config);
  if (pos >= 0)
    _UnserializeApplyConfig(config);
  else
    _RecordPresetLoadError("The preset state is incomplete.");
  return pos;
}
