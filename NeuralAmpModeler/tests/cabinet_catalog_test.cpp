#include "../CabinetCatalog.h"
#include <cassert>
#include <chrono>
#include <iostream>

using namespace nam_cabinet;

int main(int argc, char** argv)
{
  assert(argc == 2);
  const fs::path root = fs::u8path(argv[1]);
  const auto catalog = Catalog::Load(root);
  assert(catalog.cabinets.size() == 4);
  assert(catalog.microphones.size() == 7);
  assert(catalog.recordings.size() == 395);
  size_t wavCount = 0;
  for (const auto& file : fs::recursive_directory_iterator(root / "IR"))
    if (file.path().extension() == ".wav")
    {
      if (file.path().parent_path() == root / "IR")
      {
        // Flat copies may coexist during the move, but the selector uses the organized folders.
        assert(catalog.Find(file.path()) == -1);
        assert(std::any_of(catalog.recordings.begin(), catalog.recordings.end(), [&](const Recording& r) {
          return r.path.filename() == file.path().filename();
        }));
        continue;
      }
      ++wavCount;
      assert(catalog.Find(file.path()) >= 0); // Every organized WAV is reachable.
    }
  assert(wavCount == catalog.recordings.size());
  for (size_t mic = 0; mic < 5; ++mic)
    for (int angle : {0, 45})
    {
      std::set<std::pair<float, float>> points;
      for (auto index : catalog.Positions(0, mic, angle))
        points.emplace(catalog.recordings[index].center, catalog.recordings[index].grill);
      assert(points.size() == 16);
      for (float center : {0.f, 1.f, 2.f, 5.f})
        for (float grill : {0.f, 1.f, 2.f, 5.f})
          assert(points.count({center, grill}));
    }

  const auto royer = catalog.Find(root / "IR/Orange 1x12/Orange_Celestion_V30_Royer_back_121_0_from_center_1_from_grill_45_offset_LL.wav");
  assert(royer >= 0);
  const auto& r = catalog.recordings[royer];
  assert(r.center == 0 && r.grill == 1 && r.angle == 45);
  assert(catalog.microphones[r.microphone].id == "royer-121-back");
  assert(catalog.microphones[r.microphone].images.at(45).path.filename() == "r121_45.png");
  assert(catalog.cabinets[r.cabinet].image.path.filename() == "ppc112.png");
  const auto sm57 = catalog.Find(root / "IR/Orange 1x12/Orange_Celestion_V30_Shure_SM57_2_from_center_2_from_grill_LL.wav");
  assert(sm57 >= 0);
  const auto& s = catalog.recordings[sm57];
  assert(s.center == 2 && s.grill == 2 && s.angle == 0);
  assert(catalog.microphones[s.microphone].images.at(0).path.filename() == "sm57.png");
  assert(catalog.Nearest(0, s.microphone, 0, 2.3f, 1.8f) == sm57);
  assert(catalog.Nearest(0, s.microphone, 90, 0, 0) == -1);
  const auto& far = catalog.recordings[catalog.Nearest(0, s.microphone, 0, 100, 100)];
  assert(far.center == 5 && far.grill == 5);
  const auto& near = catalog.recordings[catalog.Nearest(0, s.microphone, 0, -100, -100)];
  assert(near.center == 0 && near.grill == 0);
  const auto& e609 = catalog.recordings[catalog.Nearest(0, 2, 0, 2, 0)];
  assert(e609.path.filename() == "Orange_Celestion_V30_Sennheiser_609_2_from_center_0_from_grill_LL.wav");
  const auto omitted = catalog.Find(root / "IR/Orange 1x12/Orange_Celestion_V30_Royer_front_121_0_from_center_LL.wav");
  assert(omitted >= 0 && catalog.recordings[omitted].grill == 0);

  const size_t mesa = 1, tlm = 5, shure = s.microphone;
  assert(catalog.cabinets[mesa].image.path.filename() == "thiele112.png");
  assert(catalog.microphones[tlm].images.at(0).path.filename() == "tlm103.png");
  const size_t sovtek = 2, d112 = 6;
  assert(catalog.cabinets[sovtek].image.path.filename() == "sovtek115.png");
  assert(catalog.microphones[d112].images.at(0).path.filename() == "d112.png");
  assert(catalog.microphones[d112].images.at(45).path.filename() == "d112_45.png");
  auto checkGrid = [&](size_t cab, size_t mic, std::initializer_list<int> centers, const std::string& prefix) {
    for (int angle : {0, 45})
    {
      assert(catalog.Positions(cab, mic, angle).size() == 16);
      for (int center : centers)
        for (int grill : {0, 1, 2, 5})
        {
          const auto name = prefix + std::to_string(center) + "-Ctr_" + std::to_string(grill)
                          + "-Grill_" + (angle ? "Offset" : "noOffset") + "_LL.wav";
          const auto index = catalog.Find(root / "IR" / catalog.cabinets[cab].recordingsDirectory / name);
          assert(index >= 0 && catalog.Nearest(cab, mic, angle, center, grill) == index);
          const auto& capture = catalog.recordings[index];
          assert(capture.center == center && capture.grill == grill && capture.angle == angle);
        }
    }
  };
  checkGrid(mesa, shure, {0, 1, 2, 5}, "MesaBoogie_Thiele_Celestion_C90_Shure_SM57_");
  checkGrid(mesa, 2, {0, 1, 2, 5}, "MesaBoogie_Thiele_Celestion_C90_Sennheiser_e609_");
  checkGrid(sovtek, d112, {0, 2, 3, 6}, "Sovtek_UnlabeledSpkr_AKG_D112_");
  checkGrid(sovtek, shure, {0, 2, 3, 6}, "Sovtek_UnlabeledSkpr_Shure_SM57_");
  const size_t prs = 3;
  assert(catalog.cabinets[prs].image.path.filename() == "prs212.png");
  checkGrid(prs, 0, {0, 1, 2, 5}, "PRS_Twin_Celestion_V30_Royer_R121_Front_");
  checkGrid(prs, 1, {0, 1, 2, 5}, "PRS_Twin_Celestion_V30_Royer_R121_Back_");
  checkGrid(prs, shure, {0, 1, 2, 5}, "PRS_Twin_Celestion_V30_Shure_SM57_");
  assert(catalog.Match(far, sovtek, shure) == catalog.Nearest(sovtek, shure, 0, 6, 5));
  assert(catalog.Positions(mesa, tlm, 0).empty());
  assert(catalog.Nearest(mesa, tlm, 0, 0, 0) == -1);
  for (size_t cab : {size_t{0}, mesa})
    for (size_t mic : {tlm, shure})
      for (auto place : {Placement::Inside, Placement::Outside})
      {
        const int index = catalog.RoomPosition(cab, mic, place);
        assert(index >= 0);
        const auto token = place == Placement::Inside ? "Inside" : "Outside";
        const auto name = catalog.cabinets[cab].prefix + "_" + catalog.microphones[mic].token
                        + "_Atmospheric" + token + "_G11B_LL.wav";
        assert(catalog.Find(root / "IR" / catalog.cabinets[cab].recordingsDirectory / name) == index);
        const auto other = mic == tlm ? shure : tlm;
        assert(catalog.Match(catalog.recordings[index], cab, other) == catalog.RoomPosition(cab, other, place));
      }
  assert(catalog.RoomPosition(sovtek, shure, Placement::Inside) == -1);
  assert(catalog.Match(s, mesa, shure) == catalog.Nearest(mesa, shure, 0, 2, 2));

  const auto temp = fs::temp_directory_path() / ("nam-cabinet-" + std::to_string(
    std::chrono::steady_clock::now().time_since_epoch().count()));
  struct Cleanup { fs::path path; ~Cleanup() { fs::remove_all(path); } } cleanup{temp};
  fs::create_directories(temp / "IR/nested");
  std::ifstream input(root / "cabinet-library.json");
  nlohmann::json document;
  input >> document;
  // A completely different cabinet and mic can be introduced through data alone.
  auto cabinet = document["cabinets"][0];
  cabinet["id"] = "new-cab";
  cabinet["filename_prefix"] = "New_Cab";
  cabinet["name"] = "New cabinet";
  cabinet.erase("recordings_directory");
  document["cabinets"].push_back(cabinet);
  auto mic = document["microphones"][0];
  mic["id"] = "new-mic";
  mic["filename_token"] = "New_Mic(M)";
  mic["name"] = "New microphone";
  document["microphones"].push_back(mic);
  for (const auto& item : catalog.cabinets)
  {
    const auto path = temp / item.image.path.lexically_relative(root);
    fs::create_directories(path.parent_path());
    std::ofstream(path).put('x');
  }
  for (const auto& microphone : catalog.microphones)
    for (const auto& image : microphone.images)
    {
      const auto path = temp / image.second.path.lexically_relative(root);
      fs::create_directories(path.parent_path());
      std::ofstream(path).put('x');
    }
  const auto first = temp / "IR/nested/New_Cab_New_Mic(M)_1.5_from_center_3_from_grill_45_offset_LL.wav";
  const auto second = temp / "IR/nested/New_Cab_New_Mic(M)_5_from_center_0_from_grill_LL.wav";
  std::ofstream(first).put('x');
  std::ofstream(second).put('x');
  const auto outside = temp / "IR/nested/New_Cab_New_Mic(M)_AtmosphericOutside_G11B_LL.wav";
  std::ofstream(outside).put('x');
  std::ofstream(temp / "IR/unmapped.wav").put('x');
  auto write = [&] { std::ofstream(temp / "cabinet-library.json") << document.dump(2); };
  write();
  const auto extended = Catalog::Load(temp);
  assert(extended.recordings.size() == 3);
  assert(extended.Find(first) >= 0);
  const auto& fractional = extended.recordings[extended.Find(first)];
  assert(fractional.center == 1.5f && fractional.grill == 3.f && fractional.angle == 45);
  const auto newCab = catalog.cabinets.size(), newMic = catalog.microphones.size();
  assert(extended.Nearest(newCab, newMic, 45, 5, 0) == extended.Find(first)); // Sparse set: never fabricate an IR.
  assert(extended.Nearest(newCab, newMic, 0, 1.5f, 3) == extended.Find(second));
  assert(extended.RoomPosition(newCab, newMic, Placement::Inside) == -1);
  assert(extended.RoomPosition(newCab, newMic, Placement::Outside) == extended.Find(outside));
  assert(extended.Match(fractional, newCab, newMic) == extended.Find(first));
  assert(extended.Match(extended.recordings[extended.Find(outside)], newCab, newMic) == extended.Find(outside));
  assert(extended.Find(temp / first.filename()) == -1); // Same basename is not the same recording.
  assert(catalog.Find(first) == -1);

  auto rejected = [&] {
    write();
    bool failed = false;
    try { Catalog::Load(temp); } catch (const std::exception&) { failed = true; }
    assert(failed);
  };
  const auto valid = document;
  document["version"] = 2;
  rejected();
  document = valid;
  document["cabinets"][1]["id"] = document["cabinets"][0]["id"];
  rejected();
  document = valid;
  document["cabinets"][0]["image"]["path"] = "../outside.png";
  rejected();
  document = valid;
  document["cabinets"][0]["image"]["path"] = "GUI/missing.png";
  rejected();
  document = valid;
  document["microphones"][newMic]["images"].erase("45");
  rejected();
  std::cout << "Validated all " << catalog.recordings.size()
            << " bundled IRs, snapping, aliases, sparse positions, extension and invalid catalogs.\n";
}
