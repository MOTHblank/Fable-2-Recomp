// SDK-independent photo-camera math and scoped field snapshots.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>

namespace fable2::photomode {
struct Vec3 { float x, y, z; };
struct Quat { float x, y, z, w; };
struct Pose { Vec3 eye; Quat rotation; };
struct Adjustment {
  float right = 0, forward = 0, up = 0;
  float yaw = 0, pitch = 0, roll = 0;  // degrees
};
inline bool Valid(const Adjustment& a) {
  for (float v : {a.right, a.forward, a.up})
    if (!std::isfinite(v) || std::abs(v) > 100.0f) return false;
  for (float v : {a.yaw, a.pitch, a.roll})
    if (!std::isfinite(v) || std::abs(v) > 180.0f) return false;
  return true;
}
inline bool Normalize(Quat& q) {
  const float n = std::hypot(std::hypot(q.x, q.y), std::hypot(q.z, q.w));
  if (!std::isfinite(n) || n < 1e-6f) return false;
  q = {q.x/n, q.y/n, q.z/n, q.w/n};
  return true;
}
inline Quat Multiply(Quat a, Quat b) {
  return {a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
          a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
          a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,
          a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};
}
inline Vec3 Rotate(Quat q, Vec3 v) {
  const auto p = Multiply(Multiply(q, {v.x,v.y,v.z,0}), {-q.x,-q.y,-q.z,q.w});
  return {p.x,p.y,p.z};
}
inline Quat Axis(float x, float y, float z, float deg) {
  const float a = deg * 0.008726646259971648f;
  const float s = std::sin(a);
  return {x*s,y*s,z*s,std::cos(a)};
}
inline bool AdjustPose(Pose start, const Adjustment& a, Pose& out) {
  if (!Valid(a) || !Normalize(start.rotation)) return false;
  for (float v : {start.eye.x,start.eye.y,start.eye.z})
    if (!std::isfinite(v)) return false;
  const auto delta = Rotate(start.rotation, {a.right,a.forward,0});
  Pose p{{start.eye.x+delta.x,start.eye.y+delta.y,start.eye.z+delta.z+a.up},
         Multiply(Multiply(Multiply(Axis(0,0,1,a.yaw),start.rotation),
                           Axis(1,0,0,a.pitch)),Axis(0,1,0,a.roll))};
  if (!Normalize(p.rotation)) return false;
  for (float v : {p.eye.x,p.eye.y,p.eye.z})
    if (!std::isfinite(v)) return false;
  out = p;
  return true;
}

// Only fields actually overridden, plus the camera easing/follow controls.
// Do not restore unrelated depth-of-field, weather or HUD state.
inline constexpr std::array<uint32_t,16> kPoseOffsets{
    96,100,144,148,152,160,164,168,172,176,180,184,188,192,220,228};
using PoseWords = std::array<uint32_t,kPoseOffsets.size()>;
inline thread_local bool camera_override_in_progress = false;
}  // namespace fable2::photomode
