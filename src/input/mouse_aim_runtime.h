// Title-specific eligibility, shared by the guest pad and cursor boundaries.
#pragma once
#include "mouse_aim_route.h"
#include "mouse_aim_settings.h"
#include <atomic>
#include "fable2_config.h"
#include "photo_input.h"
#include "world_thread.h"
#include <rex/input/mnk/mnk_input_driver.h>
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
      !photomode::photo_raw_active.load() && !photomode::photo_menu_active.load() &&
      rex::input::mnk::IsMouseLookActive();
}
// Keep revision checking and route mutation in the same critical section.
inline bool PollLive(const Settings& cfg,uint64_t epoch,bool eligible,bool held,
                     bool& changed,bool mouse_owner,bool* detected) {
  std::lock_guard lock(route_mutex);
  changed=false;
  if (detected) *detected=false;
  if (cfg.revision!=live_settings.revision || !live_settings.mouse_direct_aim) return false;
  const auto now=Route::Clock::now();
  const bool before=route.Active();
  const bool active=route.Poll(epoch,eligible,held,now,mouse_owner);
  changed=before!=active;
  if (detected) *detected=route.Detected(now);
  return active;
}
inline void FeedWheelLive(const Settings& cfg,uint64_t epoch,int32_t amount) {
  std::lock_guard lock(route_mutex);
  if (cfg.revision!=live_settings.revision || !live_settings.mouse_direct_aim ||
      !live_settings.mouse_aim_wheel || !live_settings.mouse_aim_release) return;
  route.FeedWheel(epoch,amount,Route::Clock::now());
}
struct AimFrame {
  RouteStamp stamp{};
  Motion delta{};
  PullDecision decision{};
  int hop=0;
};
inline AimFrame PlanFrame(uint64_t epoch,uint32_t owner,uint32_t slot,uint32_t target,
                          bool hop_allowed,bool stick_idle,double aspect) {
  std::lock_guard lock(route_mutex);
  const auto now=Route::Clock::now();
  const auto& cfg=live_settings;
  if (!cfg.mouse_direct_aim || epoch!=worldthread::LoadEpoch()) return {};
  const auto raw=route.Cursor(epoch,owner,now);
  const auto stamp=route.Stamp();
  if (stamp.epoch!=epoch || stamp.owner!=owner || !route.Valid(stamp,now)) return {};
  const auto delta=CursorDelta(raw,aspect,cfg.mouse_aim_sens,
      cfg.mouse_aim_y_ratio,cfg.mouse_aim_invert_y);
  const int hop=route.Hop(epoch,owner,target!=0,
      hop_allowed && cfg.mouse_aim_release && cfg.mouse_aim_wheel,
      cfg.mouse_aim_hop_ms,now);
  const auto decision=hop?PullDecision{}:route.Pull(epoch,owner,slot,target,delta,
      cfg.mouse_aim_stickiness,cfg.mouse_aim_release,stick_idle,now,
      cfg.mouse_aim_magnet_speed,cfg.mouse_aim_assist);
  return {stamp,delta,decision,hop};
}
inline bool FrameCurrent(RouteStamp stamp) {
  if (!stamp.owner || !Allowed() || stamp.epoch!=worldthread::LoadEpoch()) return false;
  std::lock_guard lock(route_mutex);
  return route.Valid(stamp,Route::Clock::now());
}
inline void ResetFramePull(RouteStamp stamp) {
  std::lock_guard lock(route_mutex);
  if (route.Valid(stamp,Route::Clock::now())) route.ResetPull();
}
using AspectSource=float(*)();
inline std::atomic<AspectSource> aspect_source{nullptr};
inline float Aspect() {
  const auto fn=aspect_source.load();
  return fn?fn():0.0f;
}
} // namespace fable2::mouseaim
