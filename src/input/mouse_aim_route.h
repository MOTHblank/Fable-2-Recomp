// Ranged aim routing for the existing raw Direct mouse transport.
// Upstream #183 establishes the cursor tick ABI and sensitivity.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <mutex>
#include "mouse_aim_pull.h"
#include "mouse_aim_wheel.h"

namespace fable2::mouseaim {
inline constexpr auto kFresh=std::chrono::milliseconds(350);
inline Motion CursorDelta(Motion p,double aspect,double sens,double ratio,bool invert) {
  if (!std::isfinite(p.x)||!std::isfinite(p.y)) return {};
  if (!std::isfinite(aspect)||aspect<0.5||aspect>8) aspect=16.0/9.0;
  if (!std::isfinite(sens)||sens<0.00001||sens>0.01) sens=0.0007;
  if (!std::isfinite(ratio)||ratio<0.1||ratio>4) ratio=1;
  return {static_cast<float>(std::clamp(p.x*sens,-2.0,2.0)),
          static_cast<float>(std::clamp(p.y*sens*aspect*ratio*(invert?-1:1),-2.0,2.0))};
}
struct RouteStamp { uint64_t epoch=0,serial=0; uint32_t owner=0; };
// All times are on one steady clock. Callers serialize access.
class Route {
 public:
  using Clock=std::chrono::steady_clock;
  using Time=Clock::time_point;
  void Reset() { const auto next=serial_+1; *this={}; serial_=next; }
  RouteStamp Stamp() const { return {epoch_,serial_,owner_}; }
  bool Valid(RouteStamp stamp,Time now) const {
    return active_ && Detected(now) && stamp.serial==serial_ &&
        stamp.epoch==epoch_ && stamp.owner==owner_;
  }
  bool Active() const { return active_; }
  bool Blocked() const { return blocked_; }
  bool Highlighted() const { return highlighted_; }
  bool Held() const { return held_; }
  uint32_t Owner() const { return owner_; }
  uint64_t Epoch() const { return epoch_; }
  bool Detected(Time now) const {
    return held_ && !blocked_ && owner_ && Fresh(tick_,now) && Fresh(poll_,now);
  }
  bool Poll(uint64_t epoch,bool eligible,bool held,Time now,bool mouse_owner=true) {
    if (!epoch || !eligible || !held) { Reset(); return false; }
    if (epoch!=epoch_ || (held_ && !Fresh(poll_,now))) Reset();
    epoch_=epoch; held_=true; poll_=now;
    const bool next=mouse_owner && Detected(now);
    if (active_!=next) { ++serial_; pending_={}; pull_.Reset(); wheel_={}; highlighted_=false; }
    active_=next;
    return active_;
  }
  // Return true when the aim lane owns the mouse, even if a stale sample must
  // be discarded: it must never fall through into the gameplay camera.
  bool Feed(uint64_t epoch,Motion p,Time now) {
    if (!active_) return false;
    if (epoch!=epoch_ || blocked_ || !Fresh(tick_,now) || !Fresh(poll_,now)) {
      ++serial_; pending_={}; pull_.Reset(); wheel_={}; highlighted_=false; return true;
    }
    if (std::isfinite(p.x)&&std::isfinite(p.y)) {
      pending_.x=std::clamp(pending_.x+std::clamp(p.x,-4096.0f,4096.0f),-4096.0f,4096.0f);
      pending_.y=std::clamp(pending_.y+std::clamp(p.y,-4096.0f,4096.0f),-4096.0f,4096.0f);
    }
    return true;
  }
  Motion Cursor(uint64_t epoch,uint32_t owner,Time now) {
    if (!owner || !held_ || epoch!=epoch_ || !Fresh(poll_,now)) {
      ++serial_; pending_={}; pull_.Reset(); wheel_={}; highlighted_=false; return {};
    }
    ++serial_; // a newer cursor invocation invalidates any earlier plan
    // Fail closed on multiple observed targeting objects until aim is released.
    if (owner_ && owner_!=owner) { blocked_=true; pending_={}; pull_.Reset(); wheel_={}; highlighted_=false; return {}; }
    const bool fresh=owner_ && Fresh(tick_,now);
    if (!fresh) { pull_.Reset(); wheel_={}; highlighted_=false; }
    owner_=owner; tick_=now;
    const auto p=active_ && fresh && !blocked_?pending_:Motion{};
    pending_={};
    return p;
  }
  PullDecision Pull(uint64_t epoch,uint32_t owner,uint32_t slot,uint32_t target,
                    Motion delta,double threshold,bool enabled,bool stick_idle,Time now,
                    double magnet_speed=0,double assist=1) {
    if (!active_ || blocked_ || epoch!=epoch_ || owner!=owner_ || !Fresh(poll_,now) || !Fresh(tick_,now)) {
      pull_.Reset(); return {};
    }
    return pull_.Step(slot,target,delta,threshold,enabled,stick_idle,now,magnet_speed,assist);
  }
  void ResetPull() { pull_.Reset(); }
  void FeedWheel(uint64_t epoch,int32_t amount,Time now) {
    if (active_ && !blocked_ && highlighted_ && epoch==epoch_ && Fresh(poll_,now) && Fresh(tick_,now))
      wheel_.Feed(amount,now);
    else wheel_.Clear();
  }
  int Hop(uint64_t epoch,uint32_t owner,bool highlighted,bool allowed,int interval,Time now) {
    if (!active_ || blocked_ || epoch!=epoch_ || owner!=owner_ || !Fresh(poll_,now) || !Fresh(tick_,now)) {
      highlighted_=false; wheel_.Clear(); return 0;
    }
    highlighted_=highlighted;
    if (!highlighted || !allowed) { wheel_.Clear(); return 0; }
    const int step=wheel_.Take(now,interval);
    if (step) { pull_.Reset(); pending_={}; }
    return step;
  }
 private:
  static bool Fresh(Time then,Time now) { return now>=then && now-then<=kFresh; }
  uint64_t epoch_=0,serial_=0;
  uint32_t owner_=0;
  bool held_=false,active_=false,blocked_=false;
  Time tick_{},poll_{};
  Motion pending_{};
  HighlightPull pull_{};
  WheelQueue wheel_{};
  bool highlighted_=false;
};
inline std::mutex route_mutex;
inline Route route;
inline void Reset() { std::lock_guard lock(route_mutex); route.Reset(); }
inline bool Poll(uint64_t epoch,bool eligible,bool held,bool& changed,
                 bool mouse_owner=true,bool* detected=nullptr) {
  std::lock_guard lock(route_mutex);
  const auto now=Route::Clock::now();
  const bool before=route.Active();
  const bool active=route.Poll(epoch,eligible,held,now,mouse_owner);
  changed=before!=active;
  if (detected) *detected=route.Detected(now);
  return active;
}
inline bool Feed(uint64_t epoch,float dx,float dy) {
  std::lock_guard lock(route_mutex);
  return route.Feed(epoch,{dx,dy},Route::Clock::now());
}
inline Motion Cursor(uint64_t epoch,uint32_t owner) {
  std::lock_guard lock(route_mutex);
  return route.Cursor(epoch,owner,Route::Clock::now());
}
inline PullDecision Pull(uint64_t epoch,uint32_t owner,uint32_t slot,uint32_t target,
                         Motion delta,double threshold,bool enabled,bool stick_idle,
                         double magnet_speed=0,double assist=1) {
  std::lock_guard lock(route_mutex);
  return route.Pull(epoch,owner,slot,target,delta,threshold,enabled,stick_idle,Route::Clock::now(),magnet_speed,assist);
}
inline void ResetPull() { std::lock_guard lock(route_mutex); route.ResetPull(); }
inline void FeedWheel(uint64_t epoch,int32_t amount) {
  std::lock_guard lock(route_mutex); route.FeedWheel(epoch,amount,Route::Clock::now());
}
inline int Hop(uint64_t epoch,uint32_t owner,bool highlighted,bool allowed,int interval) {
  std::lock_guard lock(route_mutex);
  return route.Hop(epoch,owner,highlighted,allowed,interval,Route::Clock::now());
}
// Only the synchronous cursor invocation may override its own target search.
inline thread_local uint32_t suppressed_search_owner=0;
inline thread_local uint32_t scaled_search_owner=0;
inline thread_local double search_scale=1;
inline thread_local RouteStamp search_stamp{};
struct SearchScope {
  explicit SearchScope(uint32_t owner,bool suppress=true,double scale=1,RouteStamp stamp={})
      :previous(suppressed_search_owner),previous_scaled(scaled_search_owner),previous_scale(search_scale),previous_stamp(search_stamp) {
    suppressed_search_owner=suppress?owner:0;
    scaled_search_owner=!suppress && scale!=1?owner:0;
    search_scale=scale; search_stamp=stamp;
  }
  ~SearchScope() {
    suppressed_search_owner=previous; scaled_search_owner=previous_scaled; search_scale=previous_scale; search_stamp=previous_stamp;
  }
  SearchScope(const SearchScope&)=delete;
  SearchScope& operator=(const SearchScope&)=delete;
  uint32_t previous,previous_scaled;
  double previous_scale;
  RouteStamp previous_stamp;
};
} // namespace fable2::mouseaim
