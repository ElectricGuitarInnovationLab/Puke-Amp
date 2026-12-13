#pragma once

#include "AssetLibrary.h"
#include <map>

namespace nam_amp
{
namespace fs = std::filesystem;

struct Sound
{
  std::string label;
  fs::path path;
};

struct Amp
{
  std::string name;
  fs::path artwork;
  std::vector<Sound> sounds;
};

struct Selection
{
  int amp = -1;
  int sound = -1;

  int Step(int direction, int count) const
  {
    if (!count) return -1;
    if (amp < 0) return direction > 0 ? 0 : count - 1;
    return (amp + direction + count) % count;
  }
};

inline Selection Find(const std::vector<Amp>& amps, const fs::path& path)
{
  const auto file = path.lexically_normal();
  for (int i = 0; i < static_cast<int>(amps.size()); ++i)
  {
    const auto& sounds = amps[i].sounds;
    for (int j = 0; j < static_cast<int>(sounds.size()); ++j)
      if (sounds[j].path.lexically_normal() == file) return {i, j};
  }
  return {};
}

inline int SoundOrder(const std::string& label)
{
  // Keep channel prefixes and take numbers on the buttons.
  if (label.find("Clean") != std::string::npos) return 0;
  if (label.find("Light Overdrive") != std::string::npos) return 1;
  if (label.find("Moderate Overdrive") != std::string::npos) return 2;
  if (label.find("Overdrive") != std::string::npos) return 3;
  if (label.find("Heavy") != std::string::npos) return 4;
  if (label.find("Lead") != std::string::npos) return 5;
  return 6;
}

inline fs::path Artwork(const fs::path& folder, const std::string& name)
{
  static const std::map<std::string, std::string> aliases{
    {"BadCat HotCat", "Bad Cat Hot Cat 15R"},
    {"Mesa Dual Rectifier", "Mesa Boogie Dual Rectifier"},
    {"MusicMan RD50", "Music Man RD-50"},
    {"Sundown Artist", "Sundown"}
  };
  auto path = folder / fs::u8path(name + ".png");
  std::error_code error;
  if (fs::is_regular_file(path, error)) return path;
  const auto alias = aliases.find(name);
  if (alias != aliases.end())
  {
    path = folder / fs::u8path(alias->second + ".png");
    if (fs::is_regular_file(path, error)) return path;
  }
  return {};
}

inline std::vector<Amp> Load(const fs::path& directory)
{
  std::map<std::string, std::vector<Sound>> groups;
  std::error_code error;
  for (fs::directory_iterator it(directory, error), end; !error && it != end; it.increment(error))
  {
    const auto& path = it->path();
    if (path.extension() != ".nam" || !it->is_regular_file(error)) continue;
    const auto stem = nam_library::PathString(path.stem());
    const auto split = stem.find(" - ");
    if (split == std::string::npos || !split || split + 3 == stem.size()) continue;
    groups[stem.substr(0, split)].push_back({stem.substr(split + 3), path});
  }

  std::vector<Amp> amps;
  for (auto& [name, sounds] : groups)
  {
    std::sort(sounds.begin(), sounds.end(), [](const Sound& a, const Sound& b) {
      const int left = SoundOrder(a.label), right = SoundOrder(b.label);
      return left == right ? a.label < b.label : left < right;
    });
    amps.push_back({name, Artwork(directory.parent_path() / "GUI" / "amps", name), std::move(sounds)});
  }
  return amps;
}
} // namespace nam_amp
