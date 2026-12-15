// Pure target-stickiness state; adapted from upstream #183.
// No guest pointers are dereferenced by this code.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
namespace fable2::mouseaim {
struct Motion { float x=0,y=0; };
inline bool Moving(Motion m) {
  return std::isfinite(m.x)&&std::isfinite(m.y)&&(m.x!=0||m.y!=0);
}
struct PullDecision { Motion delta{}; bool release=false,suppress=false; };
class HighlightPull {
 public:
  using Clock=std::chrono::steady_clock;
  using Time=Clock::time_point;
  void Reset() { *this={}; }
  PullDecision Step(uint32_t slot,uint32_t target,Motion delta,double threshold,
                    bool enabled,bool stick_idle,Time now) {
    if (!enabled || !stick_idle || (slot && !target)) {
      Reset();
      return {!slot && stick_idle && Moving(delta)?delta:Motion{},false,false};
    }
    if (slot!=slot_ || target!=target_) {
      // Retain the sweep hold when the released target becomes unhighlighted.
      if (slot || !slot_) last_sweep_={};
      pull_={}; last_pull_={}; slot_=slot; target_=target;
    }
    if (!slot) {
      if (Moving(delta)) last_sweep_=now;
      return {Moving(delta)?delta:Motion{},false,Recent(last_sweep_,now)};
    }
    if (!Recent(last_pull_,now)) pull_={};
    if (!Moving(delta)) return {};
    last_pull_=now;
    pull_.x+=delta.x; pull_.y+=delta.y;
    const double length=std::hypot(double(pull_.x),double(pull_.y));
    const double limit=std::isfinite(threshold)?std::clamp(threshold,0.0,0.5):0.1;
    if (!std::isfinite(length)) { Reset(); return {}; }
    if (length<=limit || length==0) return {};
    const double scale=(length-limit)/length;
    const Motion excess{static_cast<float>(pull_.x*scale),static_cast<float>(pull_.y*scale)};
    pull_={}; last_pull_={}; last_sweep_=now;
    return {excess,true,true};
  }
 private:
  static bool Recent(Time then,Time now) {
    return then!=Time{} && now>=then && now-then<std::chrono::milliseconds(150);
  }
  uint32_t slot_=0,target_=0;
  Motion pull_{};
  Time last_pull_{},last_sweep_{};
};
} // namespace fable2::mouseaim
