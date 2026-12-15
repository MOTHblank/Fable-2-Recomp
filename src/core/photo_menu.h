// Pure photo-panel navigation and settings mutations, shared by all inputs.
#pragma once
#include "photo_input_math.h"
#include "photo_lens.h"
#include "photo_grade_math.h"
#include <array>
namespace fable2::photomode {
enum class Row : unsigned { Fov, Dof, Focus, Range, Falloff, Strength, Roll, Hud, WorldIcons, Filter, FilterStrength, Exposure, Saturation, Contrast, Gamma, Warmth, Reset, Fly, Exit, Count };
inline constexpr unsigned kRowCount = static_cast<unsigned>(Row::Count);
inline constexpr std::array<const char*,kRowCount> kRowLabels{
  "Field of view", "Depth of field", "Focus distance", "Focus range",
  "Focus falloff", "Blur strength", "Camera roll", "Game HUD", "World markers",
  "Filter", "Filter strength", "Exposure", "Saturation", "Contrast", "Gamma", "Warmth",
  "Reset photo settings", "Resume camera movement", "Exit photo mode"
};
struct Menu {
  Grade grade{};
  bool open = false;
  bool hide_hud = false;
  bool hide_world_icons = false;
  bool wait_neutral = false;
  unsigned selected = 0;
  uint16_t previous_buttons = 0;
};
enum class MenuResult { None, Exit };
inline MenuResult EditRow(Menu& m, Adjustment& a, Lens& l, Row row, int direction) {
  if (static_cast<unsigned>(row) >= kRowCount || direction == 0) return MenuResult::None;
  const float d = direction > 0 ? 1.0f : -1.0f;
  switch (row) {
    case Row::Fov: l.fov = l.fov == 0 ? (d > 0 ? 60.0f : 150.0f) :
        (l.fov == 10 && d < 0 ? 0.0f : std::clamp(l.fov+5*d,10.0f,150.0f)); break;
    case Row::Dof: l.dof = static_cast<DofMode>((static_cast<int>(l.dof)+(d>0?1:2))%3); break;
    case Row::Focus: l.focus = std::clamp(l.focus+d,0.05f,1000.0f); break;
    case Row::Range: l.range = std::clamp(l.range+d*0.5f,0.0f,1000.0f); break;
    case Row::Falloff: l.falloff = std::clamp(l.falloff+d*0.5f,0.01f,1000.0f); break;
    case Row::Strength: l.strength = std::clamp(l.strength+d*0.1f,0.0f,1.0f); break;
    case Row::Roll: a.roll = std::remainder(a.roll+d*5,360.0f); break;
    case Row::Hud: m.hide_hud = !m.hide_hud; break;
    case Row::WorldIcons: m.hide_world_icons = !m.hide_world_icons; break;
    case Row::Filter: m.grade.preset=(m.grade.preset+static_cast<unsigned>(kFilters.size())+(direction>0?1u:static_cast<unsigned>(kFilters.size())-1u))%static_cast<unsigned>(kFilters.size()); m.grade.strength=1; break;
    case Row::FilterStrength: m.grade.strength=std::clamp(m.grade.strength+d*0.1f,0.0f,1.0f); break;
    case Row::Exposure: m.grade.exposure=std::clamp(m.grade.exposure+d*0.1f,0.25f,4.0f); break;
    case Row::Saturation: m.grade.saturation=std::clamp(m.grade.saturation+d*0.1f,0.0f,2.0f); break;
    case Row::Contrast: m.grade.contrast=std::clamp(m.grade.contrast+d*0.1f,0.25f,2.0f); break;
    case Row::Gamma: m.grade.gamma=std::clamp(m.grade.gamma+d*0.1f,0.25f,3.0f); break;
    case Row::Warmth: m.grade.warmth=std::clamp(m.grade.warmth+d*0.1f,-1.0f,1.0f); break;
    case Row::Reset: m.grade={}; a = {}; l = {}; m.hide_hud = false; m.hide_world_icons = false; break;
    case Row::Fly: m.open = false; m.wait_neutral = true; break;
    case Row::Exit: return MenuResult::Exit;
    default: break;
  }
  return MenuResult::None;
}
inline void SetMenuOpen(Menu& m, bool open) {
  if (m.open != open) { m.open = open; m.wait_neutral = true; }
}
// Consume pad motion while menu is open or until controls are released after
// closing it. Back toggles; D-pad selects/adjusts; A activates the current row.
struct MenuPadResult { bool consume = false; bool exit = false; };
inline MenuPadResult Navigate(Menu& m, Adjustment& a, Lens& l, Pad p) {
  const uint16_t pressed = p.buttons & ~m.previous_buttons;
  m.previous_buttons = p.buttons;
  if (pressed & 0x0020) { SetMenuOpen(m,!m.open); return {true,false}; }
  if (m.wait_neutral) {
    if (Neutral(p)) m.wait_neutral = false;
    return {true,false};
  }
  if (!m.open) return {};
  if (pressed & 0x0001) m.selected = (m.selected+kRowCount-1)%kRowCount;
  if (pressed & 0x0002) m.selected = (m.selected+1)%kRowCount;
  const int direction = (pressed & (0x0008|0x1000)) ? 1 : (pressed & 0x0004) ? -1 : 0;
  const auto row = static_cast<Row>(m.selected);
  // Left/right changes values; actions require explicit A, not a stray arrow.
  if (m.selected >= static_cast<unsigned>(Row::Reset) && !(pressed & 0x1000))
    return {true,false};
  return {true,EditRow(m,a,l,row,direction)==MenuResult::Exit};
}
} // namespace fable2::photomode
