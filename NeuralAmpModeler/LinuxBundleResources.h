#pragma once

#include "IPlugPaths.h"

#ifdef OS_LINUX
#include <filesystem>

namespace nam_library
{
inline std::filesystem::path LinuxBundledModelsRoot()
{
  WDL_String models;
  iplug::LocateResource("Models", "", models, nullptr, nullptr, nullptr);
  const auto path = std::filesystem::u8path(models.Get());
  // LocateResource also accepts paths relative to the host's working directory.
  return path.is_absolute() ? path.lexically_normal() : std::filesystem::path{};
}
}
#endif
