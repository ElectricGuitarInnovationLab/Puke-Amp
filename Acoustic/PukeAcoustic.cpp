#include "PukeAcoustic.h"
#include "IPlug_include_in_plug_src.h"
#include "IControls.h"
#include "UITheme.h"
#include "SettingsCredits.h"
#include "EditorSize.h"
#include "IPlugPaths.h"
#include "LinuxBundleResources.h"
#include "IRValidation.h"
#include <fstream>
#include <sstream>
#include <map>

namespace fs = std::filesystem;
namespace
{
const IColor panelBrown(255, 25, 22, 20);

enum { LevelA, PanA, LevelB, PanB, InvertB, Bypass, DryWet, MakeupGain, Routing, NumParams };
constexpr int panATag = 1;

constexpr char externalPrefix[] = "external://";
constexpr char libraryPrefix[] = "library://";
constexpr char irCategory[] = "IR";
constexpr int stateVersion = 5;
using nam_library::PathString;

fs::path UserSupportRoot(const fs::path& support)
{
  const auto current = support / "Puke Amp Acoustic";
  const auto legacy = support / "PukeAcoustic";
  std::error_code ec;
  if (!fs::exists(current, ec) && fs::is_directory(legacy, ec))
  {
    fs::rename(legacy, current, ec);
    // Another instance may have completed the rename first.
    if (ec && !fs::is_directory(current, ec)) return legacy;
  }
  return current;
}

class MakeupKnob final : public IVKnobControl
{
public:
  MakeupKnob(const IRECT& bounds, const IVStyle& style, const IBitmap& bitmap)
    : IVKnobControl(bounds, MakeupGain, "Makeup Gain", style, true), mBitmap(bitmap) {}

  void DrawWidget(IGraphics& g) override
  {
    if (!mBitmap.IsValid())
    {
      IVKnobControl::DrawWidget(g);
      return;
    }
    const float radius = GetRadius();
    g.PathTransformSave();
    g.PathTransformTranslate(mWidgetBounds.MW(), mWidgetBounds.MH());
    g.PathTransformRotate(mAngle1 + static_cast<float>(GetValue()) * (mAngle2 - mAngle1));
    g.DrawFittedBitmap(mBitmap, IRECT(-radius, -radius, radius, radius));
    g.PathTransformRestore();
  }

private:
  IBitmap mBitmap;
};

std::vector<fs::path> ListFiles(const fs::path& root, const char* extension)
{
  std::vector<fs::path> files;
  if (root.empty()) return files;
  std::error_code ec;
  for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
       !ec && it != end; it.increment(ec))
  {
    const auto name = PathString(it->path().filename());
    if (name.rfind(".import-", 0) == 0)
      it.disable_recursion_pending();
    else
    {
      std::error_code fileError;
      auto suffix = PathString(it->path().extension());
      std::transform(suffix.begin(), suffix.end(), suffix.begin(),
                     [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      if (suffix == extension && it->is_regular_file(fileError)) files.push_back(it->path());
    }
  }
  std::sort(files.begin(), files.end());
  return files;
}

std::string DisplayName(const std::string& id)
{
  if (id.empty()) return "None";
  const auto stem = PathString(fs::u8path(id).stem());
  return stem.rfind("Guitar_IR_", 0) == 0 ? stem.substr(10) : stem;
}

struct CaptureInfo
{
  std::string guitar, microphone, style, position, pickup;

  std::string Label() const
  {
    auto label = guitar + " · " + (pickup.empty() ? microphone : pickup) + " · " + style;
    if (!position.empty()) label += " · " + position;
    return label;
  }
};

std::string Lowercase(std::string text)
{
  std::transform(text.begin(), text.end(), text.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return text;
}

CaptureInfo ParseCapture(const std::string& id)
{
  const auto stem = PathString(fs::u8path(id).stem());
  CaptureInfo capture;
  for (const std::string pickup : {"Bridge Humbucker", "Neck Humbucker"})
  {
    const auto start = stem.find(" " + pickup + " ");
    if (start == std::string::npos || start == 0) continue;
    const auto style = stem.substr(start + pickup.size() + 2);
    if (style.empty()) continue;
    capture.guitar = stem.substr(0, start);
    capture.pickup = pickup;
    capture.style = style;
    return capture;
  }
  std::istringstream fields(stem);
  if (!std::getline(fields, capture.guitar, '_') || capture.guitar.empty() ||
      !std::getline(fields, capture.microphone, '_') || capture.microphone.empty() ||
      !std::getline(fields, capture.style, '_') || capture.style.empty())
    return {};
  if (!fields.eof())
  {
    std::getline(fields, capture.position);
    if (capture.position != "Left" && capture.position != "Right" && capture.position != "Center")
      return {};
  }
  if (id.rfind("AcousticGuitar/", 0) == 0)
  {
    if (capture.guitar == "RF-Nylon") capture.guitar = "Flores 500 Classical";
    else if (capture.guitar == "BR") capture.guitar = "BR-160 Dreadnaught";
  }
  return capture;
}

std::string CurrentCaptureId(const std::string& id)
{
  constexpr char oldPrefix[] = "AcousticGuitar/Nylon_";
  if (id.rfind(oldPrefix, 0) == 0)
    return "AcousticGuitar/RF-Nylon_" + id.substr(sizeof(oldPrefix) - 1);
  return id;
}

constexpr char electricToPiezoPrefix[] = "ElectricGuitar/Electric-as-Acoustic/";

std::string CaptureLabel(const std::string& id, bool showDirection = true)
{
  const auto capture = ParseCapture(id);
  const auto label = capture.guitar.empty() ? DisplayName(id) : capture.Label();
  return showDirection && id.rfind(electricToPiezoPrefix, 0) == 0 ? "→Piezo · " + label : label;
}

void DrawMenu(IGraphics& g, const IRECT& bounds, const std::string& text)
{
  g.FillRoundRect(IColor(245, 53, 47, 40), bounds, 5.f);
  auto label = text + "  ▾";
  auto textBounds = bounds.GetHPadded(-6.f);
  IRECT measured;
  const auto style = IText(15, COLOR_WHITE);
  g.MeasureText(style, label.c_str(), measured);
  if (!text.empty() && measured.W() > textBounds.W())
  {
    auto shortened = text;
    do
    {
      size_t end = shortened.size() - 1;
      while (end > 0 && (static_cast<unsigned char>(shortened[end]) & 0xc0) == 0x80) --end;
      shortened.resize(end);
      label = shortened + "…  ▾";
      g.MeasureText(style, label.c_str(), measured);
    } while (!shortened.empty() && measured.W() > textBounds.W());
  }
  g.DrawText(style, label.c_str(), textBounds);
}

class CaptureMenu final : public IControl
{
public:
  CaptureMenu(const IRECT& bounds, PukeAcoustic& plugin, int slot)
  : IControl(bounds), mPlugin(plugin), mSlot(slot) {}

  void Draw(IGraphics& g) override
  {
    DrawMenu(g, mRECT, CaptureLabel(mPlugin.Selection(mSlot)));
  }

  void OnMouseDown(float, float, const IMouseMod&) override
  {
    mMenu.Clear();
    mChoices = {""};
    mMenu.AddItem("None")->SetChecked(mPlugin.Selection(mSlot).empty());
    mMenu.AddItem("Load WAV…");
    mMenu.AddItem("Import WAV to Library…");
    mMenu.AddItem("Import IR Folder…");
    auto* acoustic = new IPopupMenu();
    auto* dreadnaught = new IPopupMenu();
    auto* classical = new IPopupMenu();
    acoustic->AddItem("BR-160 Dreadnaught", dreadnaught);
    acoustic->AddItem("RF Nylon Classical", classical);
    auto* electric = new IPopupMenu();
    auto* electricToPiezo = new IPopupMenu();
    auto* factory = new IPopupMenu();
    auto* library = new IPopupMenu();
    const auto selected = mPlugin.Selection(mSlot);
    auto addCapture = [&](IPopupMenu& menu, const std::string& id, const std::string& label) {
      menu.AddItem(new IPopupMenu::Item(label.c_str(), IPopupMenu::Item::kNoFlags,
                                        static_cast<int>(mChoices.size())))->SetChecked(id == selected);
      mChoices.push_back(id);
    };
    for (const auto& id : mPlugin.Library())
    {
      if (id.rfind("AcousticGuitar/", 0) == 0)
      {
        const auto capture = ParseCapture(id);
        if (capture.guitar == "BR-160 Dreadnaught" || capture.guitar == "Flores 500 Classical")
        {
          auto* menu = capture.guitar == "BR-160 Dreadnaught" ? dreadnaught : classical;
          auto label = capture.microphone + " · " + capture.style;
          if (!capture.position.empty()) label += " · " + capture.position;
          addCapture(*menu, id, label);
        }
        else addCapture(*acoustic, id, CaptureLabel(id));
      }
      else if (id.rfind(electricToPiezoPrefix, 0) == 0)
        addCapture(*electricToPiezo, id, CaptureLabel(id, false));
      else if (id.rfind("ElectricGuitar/", 0) == 0)
        addCapture(*electric, id, CaptureLabel(id));
      else
        addCapture(*factory, id, id);
    }
    for (const auto& path : ListFiles(mPlugin.IRLibraryDirectory(), ".wav"))
    {
      const auto relative = PathString(path.lexically_relative(mPlugin.IRLibraryDirectory()), true);
      addCapture(*library, std::string(libraryPrefix) + irCategory + "/" + relative, relative);
    }
    acoustic->RemoveEmptySubmenus();
    mMenu.AddItem("Piezo→Acoustic Guitar", acoustic);
    mMenu.AddItem("Piezo→Electric Guitar", electric);
    mMenu.AddItem("Electric Guitar→Piezo", electricToPiezo);
    mMenu.AddItem("Factory IRs", factory);
    mMenu.AddItem("My IR Library", library);
    mMenu.RemoveEmptySubmenus();
    GetUI()->CreatePopupMenu(*this, mMenu, mRECT);
  }

  void OnPopupMenuSelection(IPopupMenu* menu, int) override
  {
    auto* item = menu ? menu->GetChosenItem() : nullptr;
    if (!item) return;
    if (menu != &mMenu || menu->GetChosenItemIdx() == 0)
    {
      const int choice = menu == &mMenu ? 0 : item->GetTag();
      if (choice >= 0 && choice < static_cast<int>(mChoices.size()) && !mPlugin.Choose(mSlot, mChoices[choice]))
        GetUI()->ShowMessageBox("The selected IR could not be loaded.", "IR load", kMB_OK);
      return;
    }

    const int action = menu->GetChosenItemIdx();
    WDL_String file, directory;
    auto completion = [plugin = &mPlugin, slot = mSlot, action](const WDL_String& file, const WDL_String& directory) {
      if (action == 3)
        plugin->ImportIRs(directory.Get());
      else if (action == 2)
        plugin->ImportIRs(file.Get());
      else if (file.GetLength() && !plugin->LoadIR(slot, file.Get()) && plugin->GetUI())
        plugin->GetUI()->ShowMessageBox("Choose a readable mono WAV impulse response.", "IR load", kMB_OK);
    };
    if (action == 3)
      GetUI()->PromptForDirectory(directory, completion);
    else
      GetUI()->PromptForFile(file, directory, EFileAction::Open, "wav", completion);
  }

private:
  PukeAcoustic& mPlugin;
  int mSlot;
  IPopupMenu mMenu;
  std::vector<std::string> mChoices;
};

class PresetMenu final : public IControl
{
public:
  PresetMenu(const IRECT& bounds, PukeAcoustic& plugin) : IControl(bounds), mPlugin(plugin) {}

  void Draw(IGraphics& g) override
  {
    DrawMenu(g, mRECT, mPlugin.GetPresetNameText());
  }

  void OnMouseDown(float, float, const IMouseMod&) override
  {
    mMenu.Clear();
    mMenu.AddItem("Open Preset…");
    mMenu.AddItem("Save Preset As…");
    mRevealFolder = mMenu.AddItem("Reveal User Presets Folder");
    mFiles.clear();
    auto addPresets = [&](IPopupMenu& menu, const fs::path& directory, const std::vector<fs::path>& files) {
      for (const auto& file : files)
      {
        const auto label = PathString(file.lexically_relative(directory).replace_extension(), true);
        menu.AddItem(new IPopupMenu::Item(label.c_str(), IPopupMenu::Item::kNoFlags,
                                          static_cast<int>(mFiles.size())));
        mFiles.push_back(file);
      }
    };
    const auto factoryDir = mPlugin.FactoryPresetDirectory();
    const auto factoryFiles = ListFiles(factoryDir, ".fxp");
    if (!factoryFiles.empty())
    {
      auto* factory = new IPopupMenu();
      addPresets(*factory, factoryDir, factoryFiles);
      mMenu.AddItem("Factory Presets", factory);
    }
    const auto userFiles = ListFiles(mPlugin.PresetDirectory(), ".fxp");
    if (!userFiles.empty()) mMenu.AddSeparator();
    addPresets(mMenu, mPlugin.PresetDirectory(), userFiles);
    GetUI()->CreatePopupMenu(*this, mMenu, mRECT);
  }

  void OnPopupMenuSelection(IPopupMenu* menu, int) override
  {
    auto* item = menu ? menu->GetChosenItem() : nullptr;
    if (!item) return;
    if (item == mRevealFolder)
    {
      const auto& folder = mPlugin.PresetDirectory();
      WDL_String path(PathString(folder).c_str());
      std::error_code ec;
      fs::create_directories(folder, ec);
      if (ec)
        GetUI()->ShowMessageBox("Could not open the user presets folder.", "Presets", kMB_OK);
      else
        GetUI()->RevealPathInExplorerOrFinder(path);
      return;
    }
    if (item->GetTag() >= 0)
    {
      if (!mPlugin.LoadPreset(mFiles.at(item->GetTag())))
        GetUI()->ShowMessageBox("The preset or one of its IRs could not be loaded.", "Preset", kMB_OK);
      return;
    }

    if (menu != &mMenu || menu->GetChosenItemIdx() > 1) return;
    const bool save = menu->GetChosenItemIdx() == 1;
    std::error_code ec;
    if (save && !mPlugin.PresetDirectory().empty()) fs::create_directories(mPlugin.PresetDirectory(), ec);
    WDL_String file(save ? "Acoustic Preset.fxp" : "");
    WDL_String directory(PathString(mPlugin.PresetDirectory()).c_str());
    GetUI()->PromptForFile(file, directory, save ? EFileAction::Save : EFileAction::Open, "fxp",
      [plugin = &mPlugin, save](const WDL_String& file, const WDL_String&) {
        if (!file.GetLength()) return;
        auto path = fs::u8path(file.Get());
        if (save && path.extension().empty()) path += ".fxp";
        const bool success = save ? plugin->SavePreset(path) : plugin->LoadPreset(path);
        if (!success && plugin->GetUI())
          plugin->GetUI()->ShowMessageBox(save ? "The preset could not be saved." :
            "The preset or one of its IRs could not be loaded.", "Preset", kMB_OK);
      });
  }

private:
  PukeAcoustic& mPlugin;
  IPopupMenu mMenu;
  IPopupMenu::Item* mRevealFolder = nullptr;
  std::vector<fs::path> mFiles;
};
}


PukeAcoustic::PukeAcoustic(const InstanceInfo& info) : Plugin(info, MakeConfig(NumParams, 1))
{
  GetParam(LevelA)->InitGain("A Level", 0., -60., 12., 0.1);
  GetParam(PanA)->InitDouble("A Pan", 0., -100., 100., 1., "%");
  GetParam(LevelB)->InitGain("B Level", 0., -60., 12., 0.1);
  GetParam(PanB)->InitDouble("B Pan", 0., -100., 100., 1., "%");
  GetParam(InvertB)->InitBool("B Invert polarity", false);
  GetParam(Bypass)->InitBool("IR Bypass", false);

  GetParam(DryWet)->InitDouble("Dry/Wet", 90., 0., 100., 1., "%");

  GetParam(MakeupGain)->InitGain("Makeup Gain", 24., -24., 24., 0.1);
  GetParam(Routing)->InitEnum("IR Routing", 0, {"Parallel", "Series"});

  WDL_String support;
  AppSupportPath(support, false);
  if (support.GetLength())
  {
    const auto userRoot = UserSupportRoot(fs::u8path(support.Get()));
    mLibraryRoot = userRoot / "Library";
    mPresetDirectory = userRoot / "Presets";
  }

#ifdef OS_LINUX
  const auto models = nam_library::LinuxBundledModelsRoot();
#else
  WDL_String resources;
#ifdef OS_WIN
  BundleResourcePath(resources, gHINSTANCE);
#elif defined OS_MAC
  BundleResourcePath(resources, GetBundleID());
#endif
  const auto models = resources.GetLength() ? fs::u8path(resources.Get()) / "Models" : fs::path{};
#endif
  if (!models.empty())
  {
    mRoot = models / "Instruments";
    for (const auto& path : ListFiles(mRoot, ".wav"))
    {
      auto id = PathString(path.lexically_relative(mRoot), true);
      const auto current = CurrentCaptureId(id);
      // An incremental installation can still contain the old copy.
      if (current != id && fs::is_regular_file(mRoot / fs::u8path(current))) continue;
      mLibrary.push_back(id);
    }
    std::sort(mLibrary.begin(), mLibrary.end());
    auto initial = mLibrary.end();
    for (auto it = mLibrary.begin(); it != mLibrary.end(); ++it)
    {
      const auto capture = ParseCapture(*it);
      if (capture.microphone.empty() || capture.style != "Universal") continue;
      if (initial == mLibrary.end()) initial = it;
      if (capture.position == "Center")
      {
        initial = it;
        break;
      }
    }
    if (initial != mLibrary.end()) Choose(0, *initial);
  }

  mMakeGraphicsFunc = [&]() {
    constexpr float scaleFactor = static_cast<float>(PLUG_WIDTH) / ACOUSTIC_LAYOUT_WIDTH;
    static_assert(ACOUSTIC_LAYOUT_HEIGHT * scaleFactor == PLUG_HEIGHT);
    auto* graphics = MakeGraphics(*this, ACOUSTIC_LAYOUT_WIDTH, ACOUSTIC_LAYOUT_HEIGHT, PLUG_FPS, scaleFactor);
    graphics->SetScaleConstraints(static_cast<float>(PLUG_MIN_WIDTH) / ACOUSTIC_LAYOUT_WIDTH,
                                  static_cast<float>(PLUG_MAX_WIDTH) / ACOUSTIC_LAYOUT_WIDTH);
    return graphics;
  };
  mLayoutFunc = [&](IGraphics* g) {
    if (g->NControls()) return;
    g->SetLayoutOnResize(false);
#if !defined(OS_MAC) || !defined(VST3_API)
    g->AttachCornerResizer(EUIResizerMode::Scale, false);
#endif
    g->AttachTextEntryControl();
    g->LoadFont("Roboto-Regular", ROBOTO_FN);
    g->LoadFont("Roboto-Bold", "Roboto-Bold.ttf");
    const auto image = g->LoadBitmap(GUITAR_FN);
    g->AttachControl(new ILambdaControl(g->GetBounds(), [image](ILambdaControl*, IGraphics& ctx, IRECT& bounds) {
      ctx.FillRect(IColor(255, 30, 26, 23), bounds);
      if (image.IsValid()) ctx.DrawFittedBitmap(image, bounds);
      ctx.FillRoundRect(panelBrown.WithOpacity(220.f / 255.f), IRECT(20, 20, 372, 430), 9.f);
    }, 0, false, false, kNoParameter, true));
    const auto logo = g->LoadSVG("puke.svg");
    g->AttachControl(new ISVGButtonControl(IRECT(38, 30, 122, 73), [](IControl* c) {
      c->GetUI()->OpenURL("https://puke.studio");
    }, logo, logo));
    g->AttachControl(new IVLabelControl(IRECT(125, 30, 368, 73), "Puke Amp Acoustic",
      nam_ui::TitleStyle()))->SetIgnoreMouse(true);

    struct CaptureArt
    {
      IBitmap bitmap;
      IRECT visible;
    };
    std::map<std::string, CaptureArt> artwork;
    if (!mRoot.empty())
    {
      for (const auto& path : ListFiles(mRoot.parent_path() / "GUI" / "mics", ".png"))
      {
        const auto mic = Lowercase(PathString(path.stem()));
        const auto bitmap = g->LoadBitmap(PathString(path).c_str(), 1, false, 1);
        if (!bitmap.IsValid()) continue;
        IRECT visible(0, 0, bitmap.W(), bitmap.H());
        // Fit the visible microphone within each supplied transparent canvas.
        if (mic == "m149" && bitmap.W() == 3892 && bitmap.H() == 2160)
          visible = IRECT(1575, 0, 2304, 2117);
        else if (mic == "c414" && bitmap.W() == 3892 && bitmap.H() == 2160)
          visible = IRECT(1616, 0, 2305, 2009);
        artwork.emplace(mic, CaptureArt{bitmap, visible});
      }
      for (const std::string guitar : {"Fly Artist", "Fly Stealth"})
      {
        auto stem = Lowercase(guitar);
        std::replace(stem.begin(), stem.end(), ' ', '_');
        const auto path = mRoot.parent_path() / "GUI" / "instruments" / (stem + ".png");
        const auto bitmap = g->LoadBitmap(PathString(path).c_str(), 1, false, 1);
        if (!bitmap.IsValid()) continue;
        IRECT visible(0, 0, bitmap.W(), bitmap.H());
        if (bitmap.W() == 887 && bitmap.H() == 1774)
          visible = guitar == "Fly Artist" ? IRECT(41, 7, 851, 1774) : IRECT(33, 14, 867, 1774);
        artwork.emplace(guitar, CaptureArt{bitmap, visible});
      }
    }
    g->AttachControl(new PresetMenu(IRECT(36, 78, 352, 108), *this));
    const auto style = DEFAULT_STYLE.WithColor(kBG, COLOR_TRANSPARENT)
      .WithLabelText(DEFAULT_LABEL_TEXT.WithFGColor(COLOR_WHITE))
      .WithValueText(DEFAULT_VALUE_TEXT.WithFGColor(COLOR_WHITE));
    const auto buttonStyle = style.WithLabelText(DEFAULT_LABEL_TEXT.WithFGColor(panelBrown))
      .WithValueText(DEFAULT_VALUE_TEXT.WithFGColor(panelBrown));
    const IColor panelTan(255, 207, 195, 180);
    const auto toggleStyle = buttonStyle.WithColor(kBG, panelTan);
    g->AttachControl(new ILambdaControl(IRECT(372, 58, ACOUSTIC_LAYOUT_WIDTH, ACOUSTIC_LAYOUT_HEIGHT),
      [this, artwork](ILambdaControl*, IGraphics& ctx, IRECT& bounds) {
        const std::array<std::string, 2> ids{Selection(0), Selection(1)};
        if (ids[0].empty() && ids[1].empty())
        {
          static constexpr const char* lines[] = {
            "Puke Amp Acoustic was designed to allow",
            "piezo signals from undersaddle pickups",
            "and other tranducers to be filtered with",
            "impulse responses captured from mic'd",
            "acoustic guitars, electric guitars, and more.",
            "",
            "Select an impulse response from the menu",
            "to apply a filter to the signal. If desired,",
            "blend in some of the incoming dry signal",
            "with the filtered impulse response signal."
          };
          constexpr float lineHeight = 25.f;
          auto card = bounds.GetCentredInside(bounds.W() - 16.f, std::size(lines) * lineHeight + 24.f);
          ctx.FillRoundRect(panelBrown.WithOpacity(0.94f), card, 8.f);
          auto body = card.GetVPadded(-12.f);
          const auto text = IText(20, COLOR_WHITE, "Roboto-Regular", EAlign::Center);
          for (const auto* line : lines)
            ctx.DrawText(text, line, body.ReduceFromTop(lineHeight));
          return;
        }
        const bool paired = !ids[0].empty() && !ids[1].empty();
        for (int slot = 0; slot < 2; ++slot)
        {
          if (ids[slot].empty()) continue;
          const auto capture = ParseCapture(ids[slot]);
          if (capture.guitar.empty()) continue;
          auto area = paired ? bounds.SubRectHorizontal(2, slot) : bounds;
          auto card = area.ReduceFromBottom(108.f).GetPadded(-8.f);
          ctx.FillRoundRect(panelBrown.WithOpacity(0.94f), card, 8.f);
          card = card.GetHPadded(-12.f);
          const auto detail = IText(14, COLOR_WHITE, "Roboto-Regular", EAlign::Near);
          const auto title = IText(20, IColor(255, 239, 207, 159), "Roboto-Bold", EAlign::Near);
          const bool electric = !capture.pickup.empty();
          const auto heading = std::string(slot ? "B  /  " : "A  /  ") + (electric ? capture.guitar : capture.microphone);
          ctx.DrawText(title, heading.c_str(), card.ReduceFromTop(30.f));
          const auto source = electric ? "Pickup   " + capture.pickup : "Guitar   " + capture.guitar;
          ctx.DrawText(detail, source.c_str(), card.ReduceFromTop(19.f));
          ctx.DrawText(detail, ("Style   " + capture.style).c_str(), card.ReduceFromTop(19.f));
          if (!capture.position.empty())
            ctx.DrawText(detail, ("Mic position   " + capture.position).c_str(), card.ReduceFromTop(19.f));

          const auto it = artwork.find(electric ? capture.guitar : Lowercase(capture.microphone));
          if (it == artwork.end()) continue;
          const auto& art = it->second;
          const auto& src = art.visible;
          const float scale = std::min(area.W() / src.W(), area.H() / src.H());
          const auto dest = area.GetCentredInside(src.W() * scale, src.H() * scale);
          ctx.PathTransformSave();
          ctx.PathTransformTranslate(dest.L, dest.T);
          ctx.PathTransformScale(scale);
          ctx.DrawBitmap(art.bitmap, IRECT(0, 0, src.W(), src.H()), int(src.L), int(src.T), nullptr);
          ctx.PathTransformRestore();
        }
      }, 0, false, false, kNoParameter, true));
    for (int i = 0; i < 2; ++i)
    {
      const float y = 120.f + 126.f * i;
      g->AttachControl(new ITextControl(IRECT(34,y,94,y+32), i ? "IR B" : "IR A", IText(18, COLOR_WHITE)));
      g->AttachControl(new CaptureMenu(IRECT(98,y,352,y+32), *this, i));
      g->AttachControl(new IVKnobControl(IRECT(38,y+36,131,y+118), i ? LevelB : LevelA, "Level", style, true));
      g->AttachControl(new IVKnobControl(IRECT(140,y+36,233,y+118), i ? PanB : PanA, "Pan", style, true),
                       i ? kNoTag : panATag);
    }
    auto* routing = g->AttachControl(new IVToggleControl(IRECT(244, 174, 353, 220), Routing, "IR routing",
                                                        toggleStyle, "Parallel", "Series"));
    routing->SetTooltip("Parallel blends A and B. Series sends A into B.");
    const IRECT mixPanel(244, 279, 353, 367);
    g->AttachControl(new ILambdaControl(mixPanel,
      [panelTan](ILambdaControl*, IGraphics& ctx, IRECT& bounds) {
        ctx.FillRoundRect(panelTan, bounds, 6.f);
      }, 0, false, false, kNoParameter, true))->SetIgnoreMouse(true);
    const auto mixStyle = buttonStyle.WithLabelText(buttonStyle.labelText.WithSize(10.f))
                                     .WithValueText(buttonStyle.valueText.WithSize(11.f));
    g->AttachControl(new MakeupKnob(IRECT(245, 289, 303, 357), mixStyle, g->LoadBitmap("Knurled_Knob.png")));
    g->AttachControl(new IVKnobControl(IRECT(303, 289, 352, 357), DryWet, "Dry/Wet", mixStyle, true));
    g->AttachControl(new IVToggleControl(IRECT(36,375,185,421), InvertB, "B polarity", toggleStyle, "Normal", "Inverted"));
    g->AttachControl(new IVToggleControl(IRECT(200,375,352,421), Bypass, "IR processing", toggleStyle, "Active", "Bypassed"));
    const int settingsStart = g->NControls() + 1;
    auto showSettings = [g, settingsStart](bool open) {
      for (int n = 1; n < g->NControls(); ++n)
        g->GetControl(n)->Hide(open ? n < settingsStart : n >= settingsStart);
      g->SetAllControlsDirty();
    };
    g->AttachControl(new IVButtonControl(IRECT(680,20,780,54), [showSettings](IControl*) {
      showSettings(true);
    }, "Settings", buttonStyle));
    g->AttachControl(new ILambdaControl(g->GetBounds(), [image](ILambdaControl*, IGraphics& ctx, IRECT& bounds) {
      if (image.IsValid()) ctx.DrawFittedBitmap(image, bounds);
      ctx.FillRoundRect(IColor(228,25,22,20), IRECT(20,20,605,430), 9.f);
    }, 0, false, false, kNoParameter, true));
    const auto text = IText(16, COLOR_WHITE);
    auto label = [g, text](int top, const char* value) {
      g->AttachControl(new ITextControl(IRECT(32,top,595,top+28), value, text));
    };
    label(34, PLUG_NAME " Settings");
    label(79, "Input calibration: direct mono piezo input");
    label(109, "Output: IR makeup gain, then dry blend");
    g->AttachControl(new ILambdaControl(IRECT(32,144,595,199), [this, text](ILambdaControl*, IGraphics& ctx, IRECT& bounds) {
      for (int i = 0; i < 2; ++i)
        ctx.DrawText(text, ((i ? "IR B: " : "IR A: ") + CaptureLabel(Selection(i))).c_str(), bounds.SubRectVertical(2,i));
    }, 0, false, false, kNoParameter, true));
    const auto rat = g->LoadSVG("rat.svg");
    g->AttachControl(new ISVGButtonControl(IRECT(42,240,111,315), [](IControl* c) {
      c->GetUI()->OpenURL("https://theratlab.org");
    }, rat, rat));
    WDL_String build;
    build.SetFormatted(128, "Version %s  %s  %s", PLUG_VERSION_STR, GetArchStr(), GetAPIStr());
    g->AttachControl(new nam_ui::SettingsCredits(IRECT(122,220,575,336), text, build.Get()));
    g->AttachControl(new IVButtonControl(IRECT(680,20,780,54), [showSettings](IControl*) {
      showSettings(false);
    }, "Close", style));
    showSettings(false);
  };
}

bool PukeAcoustic::ConstrainEditorResize(int& width, int& height) const
{
  return nam_ui::ConstrainEditorSize(width, height, GetEditorWidth(), GetEditorHeight());
}

#if defined(OS_MAC) && defined(VST3_API)
void PukeAcoustic::OnParentWindowResize(int width, int height)
{
  if (width <= 0 || height <= 0) return;
  ConstrainEditorResize(width, height);
  SetEditorSize(width, height);
  if (auto* graphics = GetUI())
  {
    const float scale = std::nextafter(static_cast<float>(width) / ACOUSTIC_LAYOUT_WIDTH,
                                       static_cast<float>(PLUG_MAX_WIDTH));
    graphics->Resize(ACOUSTIC_LAYOUT_WIDTH, ACOUSTIC_LAYOUT_HEIGHT, scale, false);
  }
}

bool PukeAcoustic::EditorResizeFromUI(int, int, bool)
{
  // The host owns the VST3 window. Requesting another resize here can re-enter onSize.
  return true;
}

void PukeAcoustic::OnUIOpen()
{
  Plugin::OnUIOpen();
  OnParentWindowResize(GetEditorWidth(), GetEditorHeight());
}
#endif

std::filesystem::path PukeAcoustic::FactoryPresetDirectory() const
{
  return mRoot.empty() ? fs::path{} : mRoot / "Presets";
}

std::filesystem::path PukeAcoustic::IRLibraryDirectory() const
{
  return mLibraryRoot.empty() ? fs::path{} : nam_library::AssetLibrary(mLibraryRoot).Category(irCategory);
}

std::string PukeAcoustic::PathFor(const std::string& id) const
{
  if (id.empty()) return {};
  if (id.compare(0, sizeof(libraryPrefix) - 1, libraryPrefix) == 0 && !mLibraryRoot.empty())
  {
    const auto path = nam_library::AssetLibrary(mLibraryRoot).Resolve(id);
    if (nam_library::AssetLibrary::IsWithin(path, IRLibraryDirectory())) return PathString(path);
  }
  else if (id.compare(0, sizeof(externalPrefix) - 1, externalPrefix) == 0)
  {
    const auto path = fs::u8path(id.substr(sizeof(externalPrefix) - 1));
    if (path.is_absolute()) return PathString(path);
  }
  else if (std::binary_search(mLibrary.begin(), mLibrary.end(), id))
    return PathString(mRoot / fs::u8path(id));

  throw std::runtime_error("Invalid impulse response reference");
}

std::string PukeAcoustic::Selection(int slot) const
{
  return RelativeId(mMixer.GetPaths()[slot]);
}

std::string PukeAcoustic::RelativeId(const std::string& path) const
{
  if (path.empty()) return {};
  const auto asset = fs::u8path(path);
  if (!mRoot.empty())
  {
    const auto id = PathString(asset.lexically_relative(mRoot), true);
    if (std::binary_search(mLibrary.begin(), mLibrary.end(), id)) return id;
  }
  if (!mLibraryRoot.empty())
  {
    const auto relative = asset.lexically_relative(IRLibraryDirectory());
    if (!relative.empty() && !relative.is_absolute() && *relative.begin() != "..")
      return std::string(libraryPrefix) + irCategory + "/" + PathString(relative, true);
  }
  return externalPrefix + path;
}

bool PukeAcoustic::Choose(int slot, const std::string& id)
{
  try
  {
    nam_acoustic::Mixer::Changes change{};
    change[slot] = PathFor(id);
    if (mMixer.Select(change).status != nam_acoustic::Mixer::Status::SUCCESS) return false;
  }
  catch (const std::exception&)
  {
    return false;
  }
  if (GetUI())
  {
    DirtyParametersFromUI();
    GetUI()->SetAllControlsDirty();
  }
  return true;
}

bool PukeAcoustic::LoadIR(int slot, const char* path)
{
  return Choose(slot, externalPrefix + std::string(path));
}

void PukeAcoustic::ImportIRs(const char* path)
{
  if (!*path || !GetUI()) return;
  if (mImport.valid() || mLibraryRoot.empty())
  {
    GetUI()->ShowMessageBox(mImport.valid() ? "An import is already running." : "User library is unavailable.",
                            "Library import", kMB_OK);
    return;
  }
  try
  {
    const auto source = fs::u8path(path);
    const nam_library::AssetLibrary library(mLibraryRoot);
    mImport = std::async(std::launch::async, [source, library] {
      return library.Import(source, irCategory, "wav", nam_library::ValidateIR);
    });
  }
  catch (const std::exception& error)
  {
    GetUI()->ShowMessageBox(error.what(), "Library import", kMB_OK);
  }
}

bool PukeAcoustic::SavePreset(const fs::path& path)
{
  IByteChunk state;
  IByteChunk::InitChunkWithIPlugVer(state);
  if (!SerializeState(state)) return false;
  // Standard VST chunk preset header, followed by the same state used for host recall.
  const uint32_t fields[] = {'CcnK', static_cast<uint32_t>(state.Size()) + 52u, 'FPCh', kFXPVersionNum,
    static_cast<uint32_t>(GetUniqueID()), static_cast<uint32_t>(GetPluginVersion(true)),
    static_cast<uint32_t>(NParams())};
  std::ofstream file(path, std::ios::binary);
  for (auto field : fields)
  {
    field = WDL_bswap_if_le(field);
    file.write(reinterpret_cast<const char*>(&field), sizeof(field));
  }
  const char name[28] = "Puke Amp Acoustic";
  file.write(name, sizeof(name));
  const auto size = WDL_bswap_if_le(static_cast<uint32_t>(state.Size()));
  file.write(reinterpret_cast<const char*>(&size), sizeof(size));
  file.write(reinterpret_cast<const char*>(state.GetData()), state.Size());
  file.close();
  if (!file) return false;
  mPresetName = DisplayName(PathString(path));
  if (GetUI()) GetUI()->SetAllControlsDirty();
  return true;
}

bool PukeAcoustic::LoadPreset(const fs::path& path)
{
  std::ifstream file(path, std::ios::binary);
  uint32_t header[15]{};
  if (!file.read(reinterpret_cast<char*>(header), sizeof(header))) return false;
  if (WDL_bswap_if_le(header[0]) != 'CcnK' || WDL_bswap_if_le(header[2]) != 'FPCh' ||
      WDL_bswap_if_le(header[3]) != kFXPVersionNum ||
      WDL_bswap_if_le(header[4]) != static_cast<uint32_t>(GetUniqueID())) return false;
  const auto size = WDL_bswap_if_le(header[14]);
  // This preset format carries two paths and a small fixed parameter block.
  if (!size || size > 1024 * 1024) return false;
  IByteChunk state;
  state.Resize(static_cast<int>(size));
  if (!file.read(reinterpret_cast<char*>(state.GetData()), size)) return false;
  int pos = 0;
  IByteChunk::GetIPlugVerFromChunk(state, pos);
  if (UnserializeState(state, pos) < 0) return false;
  mPresetName = DisplayName(PathString(path));
  OnRestoreState();
  InformHostOfPresetChange();
  if (GetUI())
  {
    DirtyParametersFromUI();
    GetUI()->SetAllControlsDirty();
  }
  return true;
}

void PukeAcoustic::OnReset()
{
  mMixer.Reset(GetSampleRate(), GetBlockSize());
  SetTailSize(2 * 8191);
}

void PukeAcoustic::ProcessBlock(sample** inputs, sample** outputs, int frames)
{
  const int channels = NOutChansConnected();
  if (!frames || !channels) return;
  auto* input = NInChansConnected() ? inputs[0] : outputs[0];
  if (!NInChansConnected()) std::fill_n(input, frames, 0.);
  const double signB = GetParam(InvertB)->Bool() ? -1. : 1.;
  const std::array<nam_acoustic::Mixer::Mix, 2> mix{{
    {DBToAmp(GetParam(LevelA)->Value()), GetParam(PanA)->Value() / 100.},
    {signB * DBToAmp(GetParam(LevelB)->Value()), GetParam(PanB)->Value() / 100.}
  }};
  mMixer.Process(input, outputs, channels, frames, mix, !GetParam(Bypass)->Bool(),
                 1. - GetParam(DryWet)->Value() / 100., GetParam(Routing)->Bool(),
                 DBToAmp(GetParam(MakeupGain)->Value()));
}

void PukeAcoustic::OnIdle()
{
  mMixer.Collect();
  auto* ui = GetUI();
  if (!ui) return;
  if (mRefresh.exchange(false)) ui->SetAllControlsDirty();
  if (auto* pan = ui->GetControlWithTag(panATag))
  {
    const auto paths = mMixer.GetPaths();
    const bool feedsB = GetParam(Routing)->Bool() && !paths[0].empty() && !paths[1].empty();
    if (pan->IsDisabled() != feedsB)
    {
      pan->SetDisabled(feedsB);
      pan->SetMouseEventsWhenDisabled(false);
      pan->SetTooltip(feedsB ? "IR B pans the series output" : "Pan");
    }
  }
  if (mImport.valid() && mImport.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
  {
    const auto result = mImport.get();
    std::ostringstream message;
    message << "Imported " << result.imported << " IR(s) into My IR Library.";
    if (result.skipped) message << "\nSkipped " << result.skipped << " file(s) with other extensions.";
    for (const auto& error : result.errors) message << "\n" << error;
    ui->ShowMessageBox(message.str().c_str(), "Library import", kMB_OK);
  }
}

bool PukeAcoustic::SerializeState(IByteChunk& chunk) const
{
  chunk.Put(&stateVersion);
  for (const auto& path : mMixer.GetPaths()) chunk.PutStr(RelativeId(path).c_str());
  return SerializeParams(chunk);
}

int PukeAcoustic::UnserializeState(const IByteChunk& chunk, int pos)
{
  int version = 0;
  pos = chunk.Get(&version, pos);
  if (pos < 0 || version < 1 || version > stateVersion) return -1;
  nam_acoustic::Mixer::Changes changes;
  try
  {
    for (auto& change : changes)
    {
      int length = 0;
      const int start = chunk.Get(&length, pos);
      if (start < 0 || length < 0 || length > chunk.Size() - start) return -1;
      WDL_String id;
      pos = chunk.GetStr(id, pos);
      if (pos < 0 || id.GetLength() != length) return -1;
      auto current = CurrentCaptureId(id.Get());
      if (!std::binary_search(mLibrary.begin(), mLibrary.end(), current)) current = id.Get();
      if (version == 1 && length && !std::binary_search(mLibrary.begin(), mLibrary.end(), current))
        return -1;
      change = PathFor(current);
    }
  }
  catch (const std::exception&)
  {
    return -1;
  }
  int count = NumParams;
  if (version < 5) count = Routing;
  if (version < 3) count = MakeupGain;
  if (version < 2) count = DryWet;
  std::array<double, NumParams> values{};
  for (int i = 0; i < count; ++i)
  {
    pos = chunk.Get(&values[i], pos);
    if (pos < 0 || !std::isfinite(values[i])) return -1;
  }
  // Older chunks store percent dry, with zero dry implicit in version 1.
  if (version < 4) values[DryWet] = 100. - values[DryWet];
  if (mMixer.Select(changes).status != nam_acoustic::Mixer::Status::SUCCESS) return -1;
  for (int i = 0; i < NumParams; ++i) GetParam(i)->Set(values[i]);
  OnParamReset(kPresetRecall);
  mRefresh = true;
  return pos;
}
