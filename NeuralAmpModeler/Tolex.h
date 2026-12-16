#pragma once

#include "IControls.h"
#include "IPlugPaths.h"
#include "UITheme.h"
#include "AssetLibrary.h"
#include "LinuxBundleResources.h"

namespace nam_ui
{
using namespace iplug;
using namespace iplug::igraphics;

inline std::filesystem::path BundledModelsRoot(IGraphics& g)
{
#ifdef OS_LINUX
  return nam_library::LinuxBundledModelsRoot();
#else
  WDL_String root;
#ifdef OS_WIN
  const auto module = static_cast<PluginIDType>(g.GetWinModuleHandle());
  BundleResourcePath(root, module);
  if (!root.GetLength())
    PluginPath(root, module);
#elif defined OS_MAC || defined OS_IOS
  BundleResourcePath(root, g.GetBundleID());
#else
  BundleResourcePath(root, nullptr);
#endif
  if (!root.GetLength())
    return {};
  return std::filesystem::u8path(root.Get()) / "Models";
#endif
}

// iGraphics owns the cached pixels. Controls retain lightweight single-frame
// handles for this editor only, including when the host changes draw scale.
struct Tolex
{
  explicit Tolex(IGraphics& g)
  {
    const auto root = BundledModelsRoot(g);
    if (root.empty())
      return;
    const auto load = [&](const char* name) {
      const auto path = root / "GUI" / "other" / name;
      std::error_code error;
      if (!std::filesystem::is_regular_file(path, error))
        return IBitmap{};
      return g.LoadBitmap(nam_library::PathString(path).c_str(), 1, false, 1);
    };
    background = load("PA_Tolex.png");
    plate = load("PA_Plate.png");
    button = load("PA_Button.png");
    glass = load("PA_Glass.png");
    knob = load("PA_Knob.png");
    meter = load("PA_Meter.png");
    on = load("PA_SwitchOn.png");
    off = load("PA_SwitchOff.png");
  }

  IBitmap background, plate, button, glass, knob, meter, on, off;
};

inline const IColor kCream(255, 248, 244, 235);

inline IText PageTitle()
{
  return Text(18, kCream, EAlign::Near).WithFont("Roboto-Bold");
}

inline void PrintedText(IGraphics& g, const IText& font, const char* str, const IRECT& bounds, const IBlend& blend)
{
  g.DrawText(font.WithFGColor(IColor(190, 0, 0, 0)), str, bounds.GetTranslated(0.f, 0.7f), &blend);
  g.DrawText(font, str, bounds, &blend);
}

inline void DrawTolex(IGraphics& g, const IBitmap& texture, const IRECT& bounds)
{
  if (texture.IsValid())
    g.DrawFittedBitmap(texture, bounds);
  else
    g.FillRect(PluginColors::BACKGROUND, bounds);
}

// Keep the trim, screws and rounded corners proportional even on narrow
// panels. Only the middle of each axis stretches to fit the destination.
inline void DrawFrame(IGraphics& g, const IBitmap& bitmap, const IRECT& bounds,
                      int cap, float edge, const IBlend* blend = nullptr)
{
  edge = std::min(edge, 0.45f * std::min(bounds.W(), bounds.H()));
  const int sx[] = {0, cap, bitmap.W() - cap, bitmap.W()};
  const int sy[] = {0, cap, bitmap.H() - cap, bitmap.H()};
  const float dx[] = {bounds.L, bounds.L + edge, bounds.R - edge, bounds.R};
  const float dy[] = {bounds.T, bounds.T + edge, bounds.B - edge, bounds.B};
  for (int y = 0; y < 3; ++y)
    for (int x = 0; x < 3; ++x)
    {
      const int w = sx[x + 1] - sx[x], h = sy[y + 1] - sy[y];
      g.PathTransformSave();
      g.PathTransformTranslate(dx[x], dy[y]);
      g.PathTransformScale((dx[x + 1] - dx[x]) / w, (dy[y + 1] - dy[y]) / h);
      g.DrawBitmap(bitmap, IRECT(0, 0, w, h), sx[x], sy[y], blend);
      g.PathTransformRestore();
    }
}

inline void DrawPlate(IGraphics& g, const IBitmap& plate, const IRECT& bounds, float edge = 18.f)
{
  if (plate.IsValid())
    DrawFrame(g, plate, bounds, 90, edge);
  else
    g.FillRoundRect(PluginColors::PANEL, bounds, 6.f);
}

inline void DrawKey(IGraphics& g, const IBitmap& button, const IRECT& bounds, bool hover,
                    bool pressed = false, const IBlend* blend = nullptr)
{
  if (!button.IsValid())
    return g.FillRoundRect(hover ? PluginColors::MOUSEOVER : PluginColors::SURFACE, bounds, 4.f, blend);
  DrawFrame(g, button, bounds, 20, 8.f, blend);
  if (pressed || hover)
    g.FillRoundRect(pressed ? IColor(85, 0, 0, 0) : IColor(22, 255, 255, 255),
                    bounds.GetPadded(-2), 4.f, blend);
}

inline void DrawKeyLabel(IGraphics& g, const IBitmap& button, const IRECT& bounds, const char* label,
                         bool hover = false, bool selected = false)
{
  DrawKey(g, button, bounds, hover);
  if (selected)
  {
    g.FillRoundRect(IColor(85, 137, 56, 255), bounds.GetPadded(-2), 4.f);
    g.DrawRoundRect(PluginColors::NAM_THEMECOLOR, bounds.GetPadded(-1), 5.f, nullptr, 1.5f);
  }
  PrintedText(g, Text(11, kCream), label, bounds.GetHPadded(-5), IBlend{});
}

class TolexPanel : public IControl
{
public:
  TolexPanel(const IRECT& bounds, const Tolex& skin)
  : IControl(bounds), mBackground(skin.background), mPlate(skin.plate) { SetIgnoreMouse(true); }

  void Draw(IGraphics& g) override
  {
    DrawTolex(g, mBackground, mRECT);
    const IRECT plate(20, 115, 580, 277);
    if (mPlate.IsValid())
    {
      for (int i = 1; i <= 5; ++i)
        g.FillRoundRect(IColor(36, 0, 0, 0), plate.GetTranslated(0, 3).GetPadded(i), 10.f + i);
      g.DrawFittedBitmap(mPlate, plate);
    }
    else
      g.FillRoundRect(PluginColors::PANEL, plate, 6.f);

    PrintedText(g, Text(20, COLOR_WHITE, EAlign::Near).WithFont("Roboto-Bold"),
                "Puke Amp", {63, 15, 270, 45}, mBlend);
    const auto label = Text(9, kCream, EAlign::Near);
    PrintedText(g, label, "PRESET", {25, 50, 200, 66}, mBlend);
    PrintedText(g, label, "AMPLIFIER", {44, 118, 220, 134}, mBlend);
    PrintedText(g, label, "AMP", {25, 293, 90, 328}, mBlend);
    PrintedText(g, label, "CABINET", {25, 345, 90, 379}, mBlend);
  }

private:
  IBitmap mBackground, mPlate;
};

inline void DrawBrowser(IGraphics& g, const IBitmap& glass, const IRECT& row, const IBlend& blend)
{
  if (!glass.IsValid() || glass.W() <= 36 || !glass.H())
  {
    g.FillRoundRect(PluginColors::SURFACE, row, 4.f, &blend);
    return;
  }

  // Scale the end caps uniformly and stretch only the middle of the glass.
  constexpr int cap = 18;
  const float scale = row.H() / glass.H();
  const float edge = cap * scale;
  const auto slice = [&](float x, float width, int sourceX, int pixels) {
    g.PathTransformSave();
    g.PathTransformTranslate(x, row.T);
    g.PathTransformScale(width / pixels, scale);
    g.DrawBitmap(glass, IRECT(0, 0, pixels, glass.H()), sourceX, 0, &blend);
    g.PathTransformRestore();
  };
  slice(row.L, edge, 0, cap);
  slice(row.L + edge, row.W() - 2 * edge, cap, glass.W() - 2 * cap);
  slice(row.R - edge, edge, glass.W() - cap, cap);
}
} // namespace nam_ui
