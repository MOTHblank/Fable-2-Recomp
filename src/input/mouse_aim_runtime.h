// Title-specific eligibility, shared by the guest pad and cursor boundaries.
#pragma once
#include "mouse_aim_route.h"
#include "mouse_aim_settings.h"
#include <atomic>
#include "fable2_config.h"
#include "photo_input.h"
#include <rex/cvar.h>
REXCVAR_DECLARE(bool, mouse_direct_look);
REXCVAR_DECLARE(bool, mouse_look);
REXCVAR_DECLARE(bool, skipHash);
namespace fable2::mouseaim {
// Session overrides never mutate config::Get() or write TOML. Share the route
// lock so a settings change always drops queued motion, pull and wheel state.
inline Settings live_settings{};
inline std::atomic<bool> live_enabled{false};
inline std::atomic<uint64_t> live_revision{0};
inline bool Enabled() { return live_enabled.load(std::memory_order_acquire); }
inline Settings GetSettings() {
  std::lock_guard lock(route_mutex);
  return live_settings;
}
inline bool Current(const Settings& s) {
  return s.revision==live_revision.load(std::memory_order_acquire);
}
inline void PublishLocked(Settings s) {
  s.revision=live_settings.revision+1;
  route.Reset();
  live_settings=s;
  live_revision.store(s.revision,std::memory_order_release);
  live_enabled.store(s.mouse_direct_aim,std::memory_order_release);
}
inline void RestoreConfig() {
  const auto& c=config::Get();
  std::lock_guard lock(route_mutex);
  PublishLocked({c.mouse_direct_aim,c.mouse_aim_sens,c.mouse_aim_y_ratio,
      c.mouse_aim_invert_y,c.mouse_aim_release,c.mouse_aim_stickiness,
      c.mouse_aim_magnet_speed,c.mouse_aim_assist,c.mouse_aim_wheel,
      c.mouse_aim_hop_ms,c.mouse_aim_suppress_keyboard_sticks});
}
inline bool SetLive(std::string_view key,std::string_view value) {
  std::lock_guard lock(route_mutex);
  auto next=live_settings;
  if (!SetSetting(next,key,value)) return false;
  PublishLocked(next);
  return true;
}
struct AimCounters {
  std::atomic<uint64_t> cursor_moves{0},release_ok{0},release_failed{0},
      magnet_nudges{0},hop_attempts{0},suppressed_searches{0},scaled_searches{0};
};
inline AimCounters counters;
inline bool Allowed() {
  return Enabled() && REXCVAR_GET(mouse_direct_look) &&
      REXCVAR_GET(mouse_look) && !REXCVAR_GET(skipHash) &&
      photomode::photo_focused.load() && !photomode::photo_capture_pending.load() &&
      !photomode::photo_raw_active.load();
}
using AspectSource=float(*)();
inline std::atomic<AspectSource> aspect_source{nullptr};
inline float Aspect() {
  const auto fn=aspect_source.load();
  return fn?fn():0.0f;
}
} // namespace fable2::mouseaim
