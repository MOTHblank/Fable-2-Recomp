// Shared across app, world service and the existing XamInputGetState wrapper.
#pragma once
#include "photo_freeze_session.h"
#include "photo_grade.h"
#include "photo_shortcut.h"
#include "photo_shortcut_store.h"
#include "world_thread.h"
#include <atomic>
#include <utility>
#include <rex/input/input_system.h>
#include <rex/input/mnk/mnk_input_driver.h>

namespace fable2::photomode {
inline std::atomic<bool> photo_focused{false};
inline std::atomic<bool> photo_hotkeys{false};
inline std::atomic<bool> photo_capture_pending{false};
inline std::mutex photo_input_mutex;
inline InputGate photo_input_gate;
inline RawMotion photo_raw{};
inline std::mutex photo_shortcut_mutex;
inline ShortcutGate photo_shortcut;
inline uint64_t photo_record_generation=0;
inline bool photo_record_drain=false;
inline std::filesystem::path photo_shortcut_path;
inline std::string photo_shortcut_save_status;
inline void SavePhotoShortcutLocked() {
  photo_shortcut_save_status=SaveShortcutPreference(photo_shortcut_path,photo_shortcut.Mask())?
      "Shortcut saved":"Could not save shortcut; active for this run only";
}
inline void InitPhotoShortcutStore(std::filesystem::path path) {
  std::lock_guard lock(photo_shortcut_mutex);
  photo_shortcut_path=std::move(path);
  if (const auto mask=LoadShortcutPreference(photo_shortcut_path)) {
    photo_shortcut.Configure(*mask);
    photo_shortcut_save_status="Saved shortcut loaded";
  }
}
inline std::string PhotoShortcutSaveStatus() {
  std::lock_guard lock(photo_shortcut_mutex);
  return photo_shortcut_save_status;
}
inline bool ConfigurePhotoShortcut(std::string_view name,bool persist=false) {
  const auto mask=ParseShortcut(name);
  if (!mask) return false;
  std::lock_guard lock(photo_shortcut_mutex);
  if (photo_shortcut.Recording()) photo_record_drain=true;
  photo_shortcut.Configure(*mask); photo_record_generation=0;
  if (persist) SavePhotoShortcutLocked();
  return true;
}
inline std::string PhotoShortcutLabel() {
  std::lock_guard lock(photo_shortcut_mutex);
  return ShortcutName(photo_shortcut.Mask());
}
inline bool PhotoShortcutRecording() {
  std::lock_guard lock(photo_shortcut_mutex);
  return photo_shortcut.Recording();
}
inline void CancelPhotoShortcutRecording() {
  std::lock_guard lock(photo_shortcut_mutex);
  photo_shortcut.Reset(); photo_record_generation=0;
  photo_record_drain=true;
}
inline bool RecordPhotoShortcut(uint64_t generation) {
  if (!generation || !photo_focused.load()) return false;
  std::lock_guard lock(photo_shortcut_mutex);
  photo_record_generation=generation;
  photo_record_drain=true;
  photo_shortcut.Record(ShortcutGate::Clock::now()); return true;
}
inline std::atomic<bool> photo_raw_active{false};
inline std::atomic<bool> photo_menu_active{false};

// Pointer is owned by the app runtime; clear under the same lock before
// shutdown. No guest call or guest buffer is needed for the host poll.
inline std::mutex photo_host_mutex;
inline rex::input::InputSystem* photo_host = nullptr;
inline void SetPhotoHost(rex::input::InputSystem* host) {
  std::lock_guard lock(photo_host_mutex);
  photo_host = host;
}
inline void SetRawRoute(bool enabled) {
  std::lock_guard lock(photo_host_mutex);
  enabled = enabled && photo_host && photo_focused.load();
  if (photo_raw_active.exchange(enabled) == enabled) return;
  {
    std::lock_guard input_lock(photo_input_mutex);
    photo_raw = {};
  }
  // This can synchronously invoke the mouse reset callback. Do not hold
  // photo_input_mutex here.
  rex::input::mnk::rex_set_host_camera_mouse(enabled);
}
inline void SetMenuRoute(bool enabled) {
  std::lock_guard lock(photo_host_mutex);
  enabled = enabled && photo_host && photo_focused.load();
  if (photo_menu_active.exchange(enabled) != enabled)
    rex::input::mnk::rex_set_host_camera_menu(enabled);
}
inline bool RoutePhotoMouse(float dx, float dy, bool reset) {
  std::lock_guard lock(photo_input_mutex);
  if (reset) photo_raw = {};
  if (!photo_raw_active.load()) return false;
  if (!reset && photo_focused.load() && !photo_menu_active.load()) AccumulateRaw(photo_raw,dx,dy);
  return true;
}
inline void SetPhotoFocus(bool focused) {
  photo_focused.store(focused);
  if (!focused) {
    Freeze().StopInteractive();
    CancelPhotoShortcutRecording();
    ClearPhotoGrade();
    SetMenuRoute(false);
    SetRawRoute(false);
    photo_capture_pending.store(false);
    std::lock_guard lock(photo_input_mutex);
    photo_input_gate = {};
    photo_raw = {};
  }
}
inline void SyncPhotoInput() {
  if (!photo_raw_active.load() && !photo_menu_active.load()) return;
  const auto request = Freeze().Get(worldthread::LoadEpoch(), FreezeSession::Clock::now());
  if (!request.active || !request.interactive || !photo_focused.load()) {
    SetMenuRoute(false);
    SetRawRoute(false);
  } else SetMenuRoute(request.menu.open);
}
inline bool PollPhotoPad(Pad& pad) {
  std::lock_guard lock(photo_host_mutex);
  rex::input::X_INPUT_STATE state{};
  if (!photo_host || !rex::input::rex_poll_host_pad(photo_host,0,&state)) return false;
  const auto& p = state.gamepad;
  pad = {static_cast<uint16_t>(p.buttons),p.left_trigger,p.right_trigger,
         static_cast<int16_t>(p.thumb_lx),static_cast<int16_t>(p.thumb_ly),
         static_cast<int16_t>(p.thumb_rx),static_cast<int16_t>(p.thumb_ry)};
  return true;
}

// Render-side hotkey poll; no extra host polling when disabled.
inline bool PollPhotoShortcut(bool allowed,uint64_t generation) {
  std::lock_guard lock(photo_shortcut_mutex);
  if (photo_shortcut.Recording() && generation!=photo_record_generation) {
    photo_shortcut.Reset(); photo_record_generation=0;
  }
  if (!allowed || !photo_focused.load()) { photo_shortcut.Reset(); return false; }
  if (!photo_shortcut.Mask() && !photo_shortcut.Recording()) return false;
  Pad pad{};
  const bool connected=PollPhotoPad(pad);
  if (photo_shortcut.Recording() && (pad.buttons&0x2000)) {
    photo_shortcut.Reset(); photo_record_generation=0;
    return false;
  }
  const auto recorded=photo_shortcut.RecordedCount();
  const bool toggle=photo_shortcut.Poll(true,connected,pad.buttons,Neutral(pad),ShortcutGate::Clock::now());
  if (recorded!=photo_shortcut.RecordedCount()) SavePhotoShortcutLocked();
  return toggle;
}

// Guest input only suppresses gameplay; it never feeds the camera or arms
// the input gate. This avoids duplicate sampling and dependence on Xam polls.
inline bool RoutePhotoPad(Pad pad) {
  const auto now = FreezeSession::Clock::now();
  const auto request = Freeze().Get(worldthread::LoadEpoch(),now);
  const bool focused = photo_focused.load();
  if (request.active && request.interactive && focused) return true;
  InputGate::Routed routed;
  {
    std::lock_guard lock(photo_input_mutex);
    routed = photo_input_gate.Route(0,focused,pad,now);
  }
  if (!routed.suppress) photo_capture_pending.store(false);
  return routed.suppress;
}
inline void TickPhotoInput(uint64_t generation, uint64_t epoch) {
  const auto now = FreezeSession::Clock::now();
  static thread_local uint64_t previous_generation = 0;
  static thread_local FreezeSession::Clock::time_point previous{};
  const float dt = generation == previous_generation
      ? std::chrono::duration<float>(now - previous).count() : 0.0f;
  previous_generation = generation;
  previous = now;
  if (!photo_focused.load()) { Freeze().StopInteractive(); SyncPhotoInput(); return; }
  photo_capture_pending.store(true);
  SetRawRoute(true);
  const auto request = Freeze().Get(epoch,now);
  SetMenuRoute(request.menu.open);
  Pad pad{};
  if (!PollPhotoPad(pad)) {
    // No input device or runtime: fail open rather than leaving the world
    // frozen and controls isolated. SDK always supplies the keyboard device
    // when enabled, including for keyboard-only players.
    Freeze().Cancel(generation);
    SetMenuRoute(false);
    SetRawRoute(false);
    return;
  }
  const bool raw_neutral=Neutral(pad);
  InputGate::Routed route;
  RawMotion mouse{};
  {
    std::lock_guard lock(photo_input_mutex);
    const bool previously_armed = photo_input_gate.Armed(generation);
    route = photo_input_gate.Route(generation,photo_focused.load(),pad,now);
    pad = photo_input_gate.Sample(generation,now);
    if (previously_armed && photo_input_gate.Armed(generation)) mouse = photo_raw;
    photo_raw = {};
  }
  if (route.exit) { Freeze().Cancel(generation); SyncPhotoInput(); return; }
  {
    std::lock_guard lock(photo_shortcut_mutex);
    if (photo_shortcut.Recording()) return;
    if (photo_record_drain) {
      if (raw_neutral) photo_record_drain=false;
      return;
    }
    if (photo_shortcut.Mask() && pad.buttons==photo_shortcut.Mask()) return;
  }
  Freeze().Advance(generation,epoch,now,pad,dt,mouse);
  SyncPhotoInput();
}
} // namespace fable2::photomode
