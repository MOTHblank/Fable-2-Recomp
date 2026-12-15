// Pure ranged-aim assist math, adapted from upstream #183.
#pragma once
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
namespace fable2::mouseaim {
inline double AssistScale(double value) {
  return std::isfinite(value) && value>0?std::clamp(value,0.5,8.0):1.0;
}
inline bool SlowMove(double x,double y,double seconds,double limit) {
  const double distance=std::hypot(x,y);
  return std::isfinite(distance) && distance>0 && std::isfinite(seconds) &&
      seconds>0 && seconds<=0.35 && std::isfinite(limit) && limit>0 &&
      distance/std::clamp(seconds,0.005,0.1)<std::min(limit,5.0);
}
inline bool NudgeStick(double x,double y,float epsilon,float& sx,float& sy) {
  sx=sy=0;
  const double length=std::hypot(x,y);
  if (!std::isfinite(length) || length<=0 || !std::isfinite(epsilon) ||
      epsilon<=0 || epsilon>=0.25f) return false;
  const double magnitude=std::min(double(epsilon)*1.05,0.25);
  sx=static_cast<float>(x/length*magnitude);
  sy=static_cast<float>(y/length*magnitude);
  return true;
}
inline uint64_t PackStick(float x,float y) {
  return (uint64_t{std::bit_cast<uint32_t>(x)}<<32)|std::bit_cast<uint32_t>(y);
}
inline double NudgeOvershoot(double dx,double dy,double ux,double uy) {
  const double along=dx*ux+dy*uy;
  return std::isfinite(along) && along>0 && along<=0.05?along:0;
}
} // namespace fable2::mouseaim
