#pragma once

#include "AmpCatalog.h"

class NAMAmpPageControl : public IControl
{
public:
  NAMAmpPageControl(const IRECT& bounds, const nam_ui::Tolex& skin) : IControl(bounds), mSkin(skin) {}

  void Open()
  {
    if (!IsHidden()) return;
    mAmps = nam_amp::Load(Browser()->BundledPath());
    mSelection = {};
    LayoutControls();
    Hide(false);
    Sync();
    GetUI()->SetAllControlsDirty();
  }

  void OnMsgFromDelegate(int tag, int, const void*) override
  {
    if (!IsHidden() && (tag == kMsgTagLoadedModel || tag == kMsgTagClearModel))
      Sync();
  }

  void OnMouseOver(float x, float y, const IMouseMod& mod) override
  {
    IControl::OnMouseOver(x, y, mod);
    mHoverX = x;
    mHoverY = y;
    SetDirty(false);
  }

  void Draw(IGraphics& g) override
  {
    nam_ui::DrawTolex(g, mSkin.background, mRECT);
    nam_ui::DrawPlate(g, mSkin.plate, Box(20, kPanelTop, 580, 392), 13.f);
    nam_ui::DrawKeyLabel(g, mSkin.button, Close(), "Close", Hover(Close()));
    nam_ui::DrawKeyLabel(g, mSkin.button, Library(), "File library / import...", Hover(Library()));
    nam_ui::DrawBrowser(g, mSkin.glass, Menu(), mBlend);
    if (Hover(Menu()))
      g.FillRoundRect(IColor(22, 255, 255, 255), Menu().GetPadded(-2), 4.f);
    nam_ui::PrintedText(g, nam_ui::Text(12, nam_ui::kCream),
                        mSelection.amp < 0 ? "Select amplifier..." : mAmps[mSelection.amp].name.c_str(),
                        Menu().GetHPadded(-22), mBlend);
    const float x = Menu().R - 16, y = Menu().MH();
    g.DrawLine(PluginColors::MUTED, x - 4, y - 2, x, y + 2);
    g.DrawLine(PluginColors::MUTED, x, y + 2, x + 4, y - 2);

    const auto stage = Stage();
    g.FillRoundRect(PluginColors::PANEL, stage, 6.f);
    if (mSelection.amp >= 0 && mImage.IsValid() && mImage.W() > 0 && mImage.H() > 0)
    {
      const float scale = std::min((stage.W() - 124) / mImage.W(), (stage.H() - 16) / mImage.H());
      g.DrawFittedBitmap(mImage, stage.GetCentredInside(mImage.W() * scale, mImage.H() * scale));
    }
    else if (mSelection.amp >= 0)
      g.DrawText(nam_ui::Text(24.f).WithFont("Roboto-Bold"), mAmps[mSelection.amp].name.c_str(), stage);
    else
    {
      g.DrawText(nam_ui::Text(16.f), mAmps.empty() ? "No bundled amplifiers found" : "Choose an amplifier", stage);
      if (!Browser()->CurrentFile().empty())
      {
        WDL_String file(Browser()->CurrentFile().c_str());
        g.DrawText(nam_ui::Text(12.f, PluginColors::MUTED), file.get_filepart(), Box(24, SoundTop(), 576, kPanelTop - 5));
      }
    }

    if (!mAmps.empty())
      for (int direction : {-1, 1})
      {
        const auto arrow = Arrow(direction);
        nam_ui::DrawKey(g, mSkin.button, arrow, Hover(arrow));
        const float cx = arrow.MW(), cy = arrow.MH();
        for (int side : {-1, 1})
          g.DrawLine(PluginColors::TEXT, cx - direction * 4, cy + side * 8, cx + direction * 4, cy, nullptr, 2.f);
      }
    if (mSelection.amp < 0) return;
    const auto& sounds = mAmps[mSelection.amp].sounds;
    for (int i = 0; i < static_cast<int>(sounds.size()); ++i)
    {
      const auto button = SoundBounds(i);
      nam_ui::DrawKeyLabel(g, mSkin.button, button, sounds[i].label.c_str(), Hover(button), i == mSelection.sound);
    }
  }

  void OnMouseDown(float x, float y, const IMouseMod&) override
  {
    if (Close().Contains(x, y))
    {
      for (const auto& [control, bounds] : mFrontPanelBounds)
        control->SetTargetAndDrawRECTs(bounds);
      mFrontPanelBounds.clear();
      Hide(true);
      GetUI()->SetAllControlsDirty();
    }
    else if (Library().Contains(x, y))
      Browser()->OpenLibraryMenu(Library());
    else if (!mAmps.empty() && Menu().Contains(x, y))
    {
      mMenu.Clear();
      for (int i = 0; i < static_cast<int>(mAmps.size()); ++i)
        mMenu.AddItem(mAmps[i].name.c_str())->SetChecked(i == mSelection.amp);
      GetUI()->CreatePopupMenu(*this, mMenu, Menu());
    }
    else if (!mAmps.empty())
    {
      const int count = static_cast<int>(mAmps.size());
      if (Arrow(-1).Contains(x, y)) Select(mSelection.Step(-1, count));
      else if (Arrow(1).Contains(x, y)) Select(mSelection.Step(1, count));
      else if (mSelection.amp >= 0)
      {
        const auto& sounds = mAmps[mSelection.amp].sounds;
        for (int i = 0; i < static_cast<int>(sounds.size()); ++i)
          if (i != mSelection.sound && SoundBounds(i).Contains(x, y))
          {
            Browser()->LoadCapture(sounds[i].path);
            return;
          }
      }
    }
  }

  void OnPopupMenuSelection(IPopupMenu* menu, int) override
  {
    if (menu && menu->GetChosenItemIdx() >= 0) Select(menu->GetChosenItemIdx());
  }

private:
  static constexpr float kPanelTop = 316.f;
  static constexpr int kMaxColumns = 3;

  void LayoutControls()
  {
    const auto knobs = Box(48, 322, 480, 388);
    const auto place = [this, knobs](IControl* control) {
      const auto bounds = control->GetRECT();
      mFrontPanelBounds.emplace_back(control, bounds);
      const int tag = control->GetTag();
      if (tag == kCtrlTagInputMeter || tag == kCtrlTagOutputMeter)
        control->SetTargetAndDrawRECTs(IRECT(bounds.L, mRECT.T + 329, bounds.R, mRECT.T + 381));
      else if (control->GetParamIdx() == kNoiseGateActive)
        control->SetTargetAndDrawRECTs(Box(484, 329, 554, 352));
      else if (control->GetParamIdx() == kEQActive)
        control->SetTargetAndDrawRECTs(Box(484, 358, 554, 381));
      else
        control->SetTargetAndDrawRECTs(knobs.GetGridCell(0, control->GetParamIdx(), 1, numKnobs));
    };
    GetUI()->ForControlInGroup("AMP_CONTROLS", place);
    GetUI()->ForControlInGroup("EQ_KNOBS", place);
  }

  NAMFileBrowserControl* Browser()
  {
    return GetUI()->GetControlWithTag(kCtrlTagModelFileBrowser)->As<NAMFileBrowserControl>();
  }

  void Select(int index)
  {
    if (index != mSelection.amp) Browser()->LoadCapture(mAmps[index].sounds.front().path);
  }

  void Sync()
  {
    const int previous = mSelection.amp;
    mSelection = nam_amp::Find(mAmps, std::filesystem::u8path(Browser()->CurrentFile()));
    if (previous != mSelection.amp)
    {
      mImage = IBitmap();
      if (mSelection.amp >= 0 && !mAmps[mSelection.amp].artwork.empty())
        mImage = GetUI()->LoadBitmap(nam_library::PathString(mAmps[mSelection.amp].artwork).c_str(), 1, false, 1);
    }
    SetDirty(false);
  }

  bool Hover(const IRECT& bounds) const { return mMouseIsOver && bounds.Contains(mHoverX, mHoverY); }
  IRECT Box(float l, float t, float r, float b) const
  { return IRECT(mRECT.L + l, mRECT.T + t, mRECT.L + r, mRECT.T + b); }
  IRECT Menu() const { return Box(198, 16, 494, 48); }
  IRECT Close() const { return Box(510, 20, 576, 46); }
  IRECT Library() const { return Box(24, 19, 186, 45); }
  float SoundTop() const
  {
    const bool twoRows = mSelection.amp >= 0 && mAmps[mSelection.amp].sounds.size() > kMaxColumns;
    return kPanelTop - (twoRows ? 68.f : 34.f);
  }
  IRECT Stage() const { return Box(24, 58, 576, SoundTop() - 6); }
  IRECT Arrow(int direction) const
  {
    const auto stage = Stage();
    const auto side = direction < 0 ? stage.GetFromLeft(62) : stage.GetFromRight(62);
    return side.GetCentredInside(38, 50);
  }
  IRECT SoundBounds(int index) const
  {
    const int count = static_cast<int>(mAmps[mSelection.amp].sounds.size());
    const int columns = std::min(count, kMaxColumns);
    const int rows = (count + columns - 1) / columns;
    const int row = index / columns;
    const int inRow = std::min(columns, count - row * columns);
    const float width = 560.f / columns;
    const float height = (kPanelTop - SoundTop()) / rows;
    const float x = 300.f + (index % columns - inRow * .5f) * width;
    const float y = SoundTop() + row * height;
    return Box(x + 4, y, x + width - 4, y + height - 5);
  }

  nam_ui::Tolex mSkin;
  std::vector<std::pair<IControl*, IRECT>> mFrontPanelBounds;
  std::vector<nam_amp::Amp> mAmps;
  nam_amp::Selection mSelection;
  float mHoverX = 0.f, mHoverY = 0.f;
  IBitmap mImage;
  IPopupMenu mMenu;
};
