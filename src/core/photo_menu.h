// Pure photo-panel navigation and settings mutations, shared by all inputs.
#pragma once
#include "photo_input_math.h"
#include "photo_lens.h"
#include "photo_grade_math.h"
#include "photo_shot_plan.h"
#include "photo_expression_plan.h"
#include "photo_environment_math.h"
#include "photo_preview_math.h"
#include <array>
namespace fable2::photomode {
enum class Row : unsigned { Fov, Dof, Focus, Range, Falloff, Strength, Roll, Hud, WorldIcons, Filter, FilterStrength, Exposure, Saturation, Contrast, Gamma, Brightness, Warmth, Tint, TimeOfDay, Bloom, BloomThreshold, SunBeams, Overlay, Fog, GroundMist, Rain, Snow, Stars, MoonGlare, SunDisc, Guide, Cinema, Delay, Burst, Interval, Expression, ExpressionHold, PlayExpression, Capture, CancelShot, RecordShortcut, DisableShortcut, Reset, Fly, Exit, Count };
inline constexpr unsigned kRowCount = static_cast<unsigned>(Row::Count);
inline constexpr std::array<const char*,kRowCount> kRowLabels{
  "Field of view", "Depth of field", "Focus distance", "Focus range",
  "Focus falloff", "Blur strength", "Camera roll", "Game HUD", "World markers",
  "Filter", "Filter strength", "Exposure", "Saturation", "Contrast", "Gamma", "Brightness", "Warmth", "Tint",
  "Time of day", "Bloom", "Bloom threshold", "Sun beams", "Overlay", "Fog", "Ground mist", "Rain", "Snow", "Stars", "Moon glare", "Sun disc",
  "Composition guide", "Cinema bars", "Timer (seconds)", "Burst count", "Burst interval",
  "Hero expression", "Expression hold", "Play expression",
  "Take photo", "Cancel capture", "Record shortcut", "Disable shortcut", "Reset photo settings", "Resume camera movement", "Exit photo mode"
};
enum class Page : unsigned { Camera, Lens, Colour, Light, World, Capture, Count };
inline constexpr unsigned kPageCount=static_cast<unsigned>(Page::Count);
inline constexpr std::array<const char*,kPageCount> kPageLabels{"Camera","Lens","Colour","Light","World","Capture"};
inline constexpr Page RowPage(Row row) {
  switch (row) {
    case Row::Fov: case Row::Roll: case Row::Guide: case Row::Cinema:
    case Row::Fly: case Row::Exit: return Page::Camera;
    case Row::Dof: case Row::Focus: case Row::Range: case Row::Falloff:
    case Row::Strength: return Page::Lens;
    case Row::Hud: case Row::WorldIcons: case Row::Expression:
    case Row::ExpressionHold: case Row::PlayExpression: return Page::World;
    case Row::Delay: case Row::Burst: case Row::Interval: case Row::Capture:
    case Row::CancelShot: case Row::RecordShortcut: case Row::DisableShortcut:
    case Row::Reset: return Page::Capture;
    default:
      if (row>=Row::Filter && row<=Row::Tint) return Page::Colour;
      if (row>=Row::TimeOfDay && row<=Row::SunDisc) return Page::Light;
      return Page::Count;
  }
}
inline constexpr unsigned FirstRow(Page page) {
  for (unsigned i=0;i<kRowCount;++i)
    if (RowPage(static_cast<Row>(i))==page) return i;
  return 0;
}
inline constexpr unsigned StepRow(unsigned selected,int direction) {
  if (selected>=kRowCount) return 0;
  const auto page=RowPage(static_cast<Row>(selected));
  for (unsigned step=1;step<=kRowCount;++step) {
    const unsigned next=(selected+(direction>0?step:kRowCount-step))%kRowCount;
    if (RowPage(static_cast<Row>(next))==page) return next;
  }
  return selected;
}
inline constexpr unsigned StepPage(unsigned selected,int direction) {
  if (selected>=kRowCount) return 0;
  const auto page=static_cast<unsigned>(RowPage(static_cast<Row>(selected)));
  return FirstRow(static_cast<Page>((page+(direction>0?1:kPageCount-1))%kPageCount));
}
enum class ShortcutAction { None, Record, Disable };
struct Menu {
  Grade grade{};
  Environment environment{};
  ShotSettings shot{};
  Guide guide=Guide::Off;
  CinemaBars cinema=CinemaBars::Off;
  unsigned expression=0;
  int expression_hold_ms=1500;
  bool open = false;
  bool hide_hud = false;
  bool hide_world_icons = false;
  bool wait_neutral = false;
  unsigned selected = 0;
  uint16_t previous_buttons = 0;
};
enum class MenuResult { None, Exit, Capture, CancelShot, Expression, RecordShortcut, DisableShortcut };
inline MenuResult EditRow(Menu& m, Adjustment& a, Lens& l, Row row, int direction) {
  if (static_cast<unsigned>(row) >= kRowCount || direction == 0) return MenuResult::None;
  const float d = direction > 0 ? 1.0f : -1.0f;
  if (row>=Row::Bloom && row<=Row::SunDisc) {
    const unsigned i=static_cast<unsigned>(row)-static_cast<unsigned>(Row::Bloom);
    m.environment.factors[i]=StepEnvironmentFactor(m.environment.factors[i],direction);
    return MenuResult::None;
  }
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
    case Row::Brightness: m.grade.brightness=std::clamp((std::round(m.grade.brightness*20)+d)/20,0.4f,2.5f); break;
    case Row::Warmth: m.grade.warmth=std::clamp(m.grade.warmth+d*0.1f,-1.0f,1.0f); break;
    case Row::Tint: m.grade.tint=std::clamp(m.grade.tint+d*0.1f,-1.0f,1.0f); break;
    case Row::TimeOfDay: m.environment.minutes=StepTime(m.environment.minutes,direction); break;
    case Row::Guide: m.guide=static_cast<Guide>((static_cast<unsigned>(m.guide)+(direction>0?1u:3u))%4u); break;
    case Row::Cinema: m.cinema=StepCinemaBars(m.cinema,direction); break;
    case Row::Delay: m.shot.delay_seconds=std::clamp(m.shot.delay_seconds+(direction>0?1:-1),0,10); break;
    case Row::Burst: m.shot.count=std::clamp(m.shot.count+(direction>0?1:-1),1,5); break;
    case Row::Interval: m.shot.interval_ms=std::clamp(m.shot.interval_ms+(direction>0?250:-250),500,2000); break;
    case Row::Expression: m.expression=(m.expression+static_cast<unsigned>(kExpressions.size())+(direction>0?1u:static_cast<unsigned>(kExpressions.size())-1u))%static_cast<unsigned>(kExpressions.size()); break;
    case Row::ExpressionHold: m.expression_hold_ms=std::clamp(m.expression_hold_ms+(direction>0?100:-100),200,6000); break;
    case Row::PlayExpression: return MenuResult::Expression;
    case Row::Capture: return MenuResult::Capture;
    case Row::CancelShot: return MenuResult::CancelShot;
    case Row::RecordShortcut: return MenuResult::RecordShortcut;
    case Row::DisableShortcut: return MenuResult::DisableShortcut;
    case Row::Reset: m.environment={}; m.shot={}; m.guide=Guide::Off; m.cinema=CinemaBars::Off; m.expression=0; m.expression_hold_ms=1500; m.grade={}; a = {}; l = {}; m.hide_hud = false; m.hide_world_icons = false; return MenuResult::CancelShot;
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
struct MenuPadResult { bool consume = false; bool exit = false; MenuResult action=MenuResult::None; };
inline MenuPadResult Navigate(Menu& m, Adjustment& a, Lens& l, Pad p) {
  const uint16_t pressed = p.buttons & ~m.previous_buttons;
  m.previous_buttons = p.buttons;
  if (pressed & 0x0020) { SetMenuOpen(m,!m.open); return {true,false}; }
  if (m.wait_neutral) {
    if (Neutral(p)) m.wait_neutral = false;
    return {true,false};
  }
  if (pressed & 0x4000) return {true,false,MenuResult::Capture}; // X / mapped key
  if (!m.open) return {};
  if (pressed & 0x0100) { m.selected=StepPage(m.selected,-1); return {true,false}; }
  if (pressed & 0x0200) { m.selected=StepPage(m.selected,1); return {true,false}; }
  if (pressed & 0x0001) m.selected=StepRow(m.selected,-1);
  if (pressed & 0x0002) m.selected=StepRow(m.selected,1);
  const int direction = (pressed & (0x0008|0x1000)) ? 1 : (pressed & 0x0004) ? -1 : 0;
  const auto row = static_cast<Row>(m.selected);
  // Left/right changes values; actions require explicit A, not a stray arrow.
  if (m.selected >= static_cast<unsigned>(Row::PlayExpression) && !(pressed & 0x1000))
    return {true,false};
  const auto action=EditRow(m,a,l,row,direction);
  return {true,action==MenuResult::Exit,action};
}
} // namespace fable2::photomode
