// Input math independent of the SDK and guest ABI.
#pragma once
#include "photo_camera_math.h"
#include <algorithm>
#include <chrono>

namespace fable2::photomode {
struct Pad {
  uint16_t buttons = 0;
  uint8_t lt = 0, rt = 0;
  int16_t lx = 0, ly = 0, rx = 0, ry = 0;
};
inline constexpr uint16_t kExitButton = 0x0010; // Start / mapped Escape
inline float Stick(int16_t raw) {
  const float magnitude = std::abs(static_cast<int>(raw));
  return std::copysign(std::clamp((magnitude - 6000.0f) / 26767.0f, 0.0f, 1.0f), raw);
}
inline float Trigger(uint8_t raw) {
  return std::max(0.0f, (float(raw) - 30.0f) / 225.0f);
}
inline bool Neutral(const Pad& p) {
  return !p.buttons && !Trigger(p.lt) && !Trigger(p.rt) &&
         !Stick(p.lx) && !Stick(p.ly) && !Stick(p.rx) && !Stick(p.ry);
}
struct RawMotion { float dx = 0, dy = 0; };
inline void AccumulateRaw(RawMotion& m, float dx, float dy) {
  if (std::isfinite(dx) && std::isfinite(dy)) {
    m.dx = std::clamp(m.dx + std::clamp(dx,-2000.0f,2000.0f),-2000.0f,2000.0f);
    m.dy = std::clamp(m.dy + std::clamp(dy,-2000.0f,2000.0f),-2000.0f,2000.0f);
  }
}
inline Adjustment Move(Adjustment a, const Pad& p, float dt, RawMotion mouse = {}) {
  if (!std::isfinite(dt) || dt < 0 || !Valid(a) ||
      !std::isfinite(mouse.dx) || !std::isfinite(mouse.dy) ||
      (Neutral(p) && mouse.dx == 0 && mouse.dy == 0)) return a;
  dt = std::min(dt, 0.1f);
  a.yaw = std::remainder(a.yaw - Stick(p.rx) * 90.0f * dt - std::clamp(mouse.dx,-2000.0f,2000.0f)*0.14323945f, 360.0f);
  a.pitch = std::clamp(a.pitch + Stick(p.ry) * 70.0f * dt - std::clamp(mouse.dy,-2000.0f,2000.0f)*0.14323945f, -89.0f, 89.0f);
  float x = Stick(p.lx), y = Stick(p.ly);
  const float length = std::max(1.0f, std::hypot(x,y));
  x /= length; y /= length;
  const float angle = a.yaw * 0.017453292519943295f;
  const float c = std::cos(angle), s = std::sin(angle);
  const float step = dt * ((p.buttons & 0x0040) ? 16.0f : 4.0f);
  a.right = std::clamp(a.right + (c*x-s*y)*step, -100.0f, 100.0f);
  a.forward = std::clamp(a.forward + (s*x+c*y)*step, -100.0f, 100.0f);
  a.up = std::clamp(a.up + (Trigger(p.rt)-Trigger(p.lt))*step, -100.0f, 100.0f);
  return a;
}

// One instance per user-0 input stream; callers serialize access.
// Entry requires neutral controls; exit drains held input for at most 500 ms.
class InputGate {
 public:
  using Clock = std::chrono::steady_clock;
  struct Routed { bool suppress = false, exit = false; };
  Routed Route(uint64_t generation, bool focused, Pad pad, Clock::time_point now) {
    if (!focused) { *this = {}; return {}; }
    if (generation) {
      if (generation_ != generation) {
        generation_ = generation;
        armed_ = false;
        sample_ = {};
        sampled_ = false;
      }
      if (!armed_) armed_ = Neutral(pad);
      if (armed_) {
        sample_ = pad;
        sample_time_ = now;
        sampled_ = true;
      }
      return {true, armed_ && (pad.buttons & kExitButton) != 0};
    }
    if (generation_) {
      generation_ = 0;
      sampled_ = false;
      release_until_ = now + std::chrono::milliseconds(500);
    }
    if (Neutral(pad)) release_until_ = {};
    return {now < release_until_, false};
  }
  bool Armed(uint64_t generation) const { return generation && generation == generation_ && armed_; }
  Pad Sample(uint64_t generation, Clock::time_point now) const {
    if (!generation || generation != generation_ || !sampled_ ||
        now < sample_time_ || now - sample_time_ > std::chrono::milliseconds(150))
      return {};
    return sample_;
  }
 private:
  uint64_t generation_ = 0;
  bool armed_ = false, sampled_ = false;
  Pad sample_{};
  Clock::time_point sample_time_{}, release_until_{};
};
} // namespace fable2::photomode
