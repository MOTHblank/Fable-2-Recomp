// Shared across app, world service and the existing XamInputGetState wrapper.
#pragma once
#include "photo_freeze_session.h"
#include "world_thread.h"
#include <atomic>

namespace fable2::photomode {
inline std::atomic<bool> photo_focused{false};
inline std::atomic<bool> photo_hotkeys{false};
// Fast inactive-path guard: only probe guest pad memory during a session or
// its bounded release window.
inline std::atomic<bool> photo_capture_pending{false};
inline std::mutex photo_input_mutex;
inline InputGate photo_input_gate;

inline void SetPhotoFocus(bool focused) {
  photo_focused.store(focused);
  if (!focused) {
    Freeze().StopInteractive();
    photo_capture_pending.store(false);
    std::lock_guard<std::mutex> lock(photo_input_mutex);
    photo_input_gate = {};
  }
}

inline bool RoutePhotoPad(Pad pad) {
  const auto now = FreezeSession::Clock::now();
  const auto request = Freeze().Get(worldthread::LoadEpoch(), now);
  const bool focused = photo_focused.load();
  const uint64_t generation = request.active && request.interactive && focused
      ? request.generation : 0;
  InputGate::Routed routed;
  {
    std::lock_guard<std::mutex> lock(photo_input_mutex);
    routed = photo_input_gate.Route(generation, focused, pad, now);
  }
  if (routed.exit) Freeze().Cancel(generation);
  if (!generation && !routed.suppress) photo_capture_pending.store(false);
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
  if (!photo_focused.load()) { Freeze().StopInteractive(); return; }
  photo_capture_pending.store(true);
  Pad pad;
  {
    std::lock_guard<std::mutex> lock(photo_input_mutex);
    pad = photo_input_gate.Sample(generation, now);
  }
  Freeze().Advance(generation, epoch, now, pad, dt);
}
} // namespace fable2::photomode
