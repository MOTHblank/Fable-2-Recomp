// Ranged aim routing for the existing raw Direct mouse transport.
// Upstream #183 establishes the cursor tick ABI and sensitivity.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <mutex>

namespace fable2::mouseaim {
struct Motion { float x=0,y=0; };
inline constexpr auto kFresh=std::chrono::milliseconds(350);
inline Motion CursorDelta(Motion p,double aspect,double sens,double ratio,bool invert) {
  if (!std::isfinite(p.x)||!std::isfinite(p.y)) return {};
  if (!std::isfinite(aspect)||aspect<0.5||aspect>8) aspect=16.0/9.0;
  if (!std::isfinite(sens)||sens<0.00001||sens>0.01) sens=0.0007;
  if (!std::isfinite(ratio)||ratio<0.1||ratio>4) ratio=1;
  return {static_cast<float>(std::clamp(p.x*sens,-2.0,2.0)),
          static_cast<float>(std::clamp(p.y*sens*aspect*ratio*(invert?-1:1),-2.0,2.0))};
}
// All times are on one steady clock. Callers serialize access.
class Route {
 public:
  using Clock=std::chrono::steady_clock;
  using Time=Clock::time_point;
  void Reset() { *this={}; }
  bool Active() const { return active_; }
  bool Poll(uint64_t epoch,bool eligible,bool held,Time now) {
    if (!epoch || !eligible || !held) { Reset(); return false; }
    if (epoch!=epoch_ || (held_ && !Fresh(poll_,now))) Reset();
    epoch_=epoch; held_=true; poll_=now;
    const bool next=!blocked_ && owner_ && Fresh(tick_,now);
    if (active_!=next) pending_={};
    active_=next;
    return active_;
  }
  // Return true when the aim lane owns the mouse, even if a stale sample must
  // be discarded: it must never fall through into the gameplay camera.
  bool Feed(uint64_t epoch,Motion p,Time now) {
    if (!active_) return false;
    if (epoch!=epoch_ || blocked_ || !Fresh(tick_,now) || !Fresh(poll_,now)) {
      pending_={}; return true;
    }
    if (std::isfinite(p.x)&&std::isfinite(p.y)) {
      pending_.x=std::clamp(pending_.x+std::clamp(p.x,-4096.0f,4096.0f),-4096.0f,4096.0f);
      pending_.y=std::clamp(pending_.y+std::clamp(p.y,-4096.0f,4096.0f),-4096.0f,4096.0f);
    }
    return true;
  }
  Motion Cursor(uint64_t epoch,uint32_t owner,Time now) {
    if (!owner || !held_ || epoch!=epoch_ || !Fresh(poll_,now)) { pending_={}; return {}; }
    // Fail closed on multiple observed targeting objects until aim is released.
    if (owner_ && owner_!=owner) { blocked_=true; pending_={}; return {}; }
    const bool fresh=owner_ && Fresh(tick_,now);
    owner_=owner; tick_=now;
    const auto p=active_ && fresh && !blocked_?pending_:Motion{};
    pending_={};
    return p;
  }
 private:
  static bool Fresh(Time then,Time now) { return now>=then && now-then<=kFresh; }
  uint64_t epoch_=0;
  uint32_t owner_=0;
  bool held_=false,active_=false,blocked_=false;
  Time tick_{},poll_{};
  Motion pending_{};
};
inline std::mutex route_mutex;
inline Route route;
inline void Reset() { std::lock_guard lock(route_mutex); route.Reset(); }
inline bool Poll(uint64_t epoch,bool eligible,bool held,bool& changed) {
  std::lock_guard lock(route_mutex);
  const bool before=route.Active();
  const bool active=route.Poll(epoch,eligible,held,Route::Clock::now());
  changed=before!=active;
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
} // namespace fable2::mouseaim
