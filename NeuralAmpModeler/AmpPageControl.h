#pragma once

#include "AmpCatalog.h"

class NAMAmpPageControl : public IControl
{
public:
  explicit NAMAmpPageControl(const IRECT& bounds) : IControl(bounds) {}

  void Open()
  {
    if (!IsHidden()) return;
    mAmps = nam_amp::Load(Browser()->BundledPath());
    mSelection = {};
    ShiftControls(kControlOffset);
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
    g.FillRect(PluginColors::BACKGROUND, mRECT);
    g.FillRoundRect(PluginColors::PANEL, Box(24, 252, 576, 394), 6.f);
    nam_ui::DrawButton(g, Close(), "Close", Hover(Close()));
    nam_ui::DrawButton(g, Library(), "File library / import...", Hover(Library()));
    nam_ui::DrawButton(g, Menu(), mSelection.amp < 0 ? "Select amplifier..." : mAmps[mSelection.amp].name.c_str(), Hover(Menu()), 14.f);
    const float x = Menu().R - 16, y = Menu().MH();
    g.DrawLine(PluginColors::MUTED, x - 4, y - 2, x, y + 2);
    g.DrawLine(PluginColors::MUTED, x, y + 2, x + 4, y - 2);

    const auto stage = Box(24, 58, 576, 178);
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
        g.DrawText(nam_ui::Text(12.f, PluginColors::MUTED), file.get_filepart(), Box(24, 184, 576, 246));
      }
    }

    if (!mAmps.empty())
      for (int direction : {-1, 1})
      {
        const auto arrow = Arrow(direction);
        g.FillRoundRect(Hover(arrow) ? PluginColors::MOUSEOVER : PluginColors::SURFACE, arrow, 5.f);
        const float cx = arrow.MW(), cy = arrow.MH();
        for (int side : {-1, 1})
          g.DrawLine(PluginColors::TEXT, cx - direction * 4, cy + side * 8, cx + direction * 4, cy, nullptr, 2.f);
      }
    if (mSelection.amp < 0) return;
    const auto& sounds = mAmps[mSelection.amp].sounds;
    for (int i = 0; i < static_cast<int>(sounds.size()); ++i)
    {
      const auto button = SoundBounds(i);
      if (i == mSelection.sound)
      {
        g.FillRoundRect(PluginColors::NAM_THEMECOLOR, button, 4.f);
        g.DrawText(nam_ui::Text(13.f), sounds[i].label.c_str(), button);
      }
      else
        nam_ui::DrawButton(g, button, sounds[i].label.c_str(), Hover(button), 13.f);
    }
  }

  void OnMouseDown(float x, float y, const IMouseMod&) override
  {
    if (Close().Contains(x, y))
    {
      ShiftControls(-kControlOffset);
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
  static constexpr float kControlOffset = 120.f;

  void ShiftControls(float offset)
  {
    const auto move = [offset](IControl* control) {
      control->SetTargetAndDrawRECTs(control->GetRECT().GetVShifted(offset));
    };
    GetUI()->ForControlInGroup("AMP_CONTROLS", move);
    GetUI()->ForControlInGroup("EQ_KNOBS", move);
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
  IRECT Arrow(int direction) const { return direction < 0 ? Box(36, 93, 74, 143) : Box(526, 93, 564, 143); }
  IRECT SoundBounds(int index) const
  {
    const int count = static_cast<int>(mAmps[mSelection.amp].sounds.size());
    const int columns = std::min(count, 3);
    const int rows = (count + columns - 1) / columns;
    const int row = index / columns;
    const int inRow = std::min(columns, count - row * columns);
    const float width = 560.f / columns;
    const float height = 68.f / rows;
    const float x = 300.f + (index % columns - inRow * .5f) * width;
    const float y = 184.f + row * height;
    return Box(x + 4, y, x + width - 4, y + height - 5);
  }

  std::vector<nam_amp::Amp> mAmps;
  nam_amp::Selection mSelection;
  float mHoverX = 0.f, mHoverY = 0.f;
  IBitmap mImage;
  IPopupMenu mMenu;
};
