#include "../AmpCatalog.h"
#include <cassert>
#include <set>

int main(int argc, char** argv)
{
  assert(argc == 2);
  using namespace nam_amp;
  const auto directory = fs::u8path(argv[1]) / "Amp";
  const auto amps = Load(directory);
  assert(amps.size() == 10);
  assert(amps[0].name == "BadCat HotCat");
  assert(amps[1].name == "Friedman Dirty Shirley");
  assert(amps[2].name == "Friedman Runt");
  assert(amps[3].name == "Laney Lionheart");
  std::set<fs::path> seen;
  for (const auto& amp : amps)
  {
    if (amp.name != "Laney Lionheart") assert(fs::is_regular_file(amp.artwork));
    assert(!amp.sounds.empty());
    for (const auto& sound : amp.sounds)
    {
      assert(sound.path == directory / (amp.name + " - " + sound.label + ".nam"));
      assert(seen.insert(sound.path).second);
    }
  }
  for (const auto& file : fs::directory_iterator(directory))
    if (file.path().extension() == ".nam") assert(seen.count(file.path()));
  const std::vector<std::string> expected{"Clean", "Light Overdrive 01", "Light Overdrive 02",
                                          "Moderate Overdrive", "Lead", "Lead Alt"};
  assert(amps[1].sounds.size() == expected.size());
  for (size_t i = 0; i < expected.size(); ++i) assert(amps[1].sounds[i].label == expected[i]);
  assert(amps[0].sounds[1].label == "Overdrive");
  assert(amps[0].sounds[2].label == "Heavy");
  assert(amps[5].sounds.back().label == "Ch 3 Walt Heavy");
  const auto lead = Find(amps, directory / "." / "Friedman Dirty Shirley - Lead.nam");
  assert(lead.amp == 1 && lead.sound == 4);
  assert(lead.Step(-1, 10) == 0 && lead.Step(1, 10) == 2);
  assert(Find(amps, amps.front().sounds.front().path).Step(-1, 10) == 9);
  assert(Find(amps, amps.back().sounds.front().path).Step(1, 10) == 0);
  const auto external = Find(amps, directory.parent_path() / "Friedman Dirty Shirley - Lead.nam");
  assert(external.amp == -1 && external.sound == -1);
  assert(external.Step(-1, 10) == 9 && external.Step(1, 10) == 0);
  assert(external.Step(1, 0) == -1);
  assert(Load(directory / "missing").empty());
}
