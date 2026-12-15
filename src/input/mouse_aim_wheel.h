// Bounded wheel target-hop queue. Callers serialize access.
#pragma once
#include <algorithm>
#include <chrono>
#include <cstdint>

namespace fable2::mouseaim {
class WheelQueue {
 public:
  using Clock=std::chrono::steady_clock;
  using Time=Clock::time_point;
  static constexpr int kDetent=120;
  static constexpr uint32_t kHopAge=0x10000u;
  void Clear() { remainder_=pending_=0; last_scroll_={}; }
  void Feed(int32_t amount,Time now) {
    if (!amount) return;
    Expire(now);
    if ((amount>0 && (remainder_<0 || pending_<0)) ||
        (amount<0 && (remainder_>0 || pending_>0))) Clear();
    const auto sum=int64_t{remainder_}+amount;
    remainder_=static_cast<int>(sum%kDetent);
    pending_=static_cast<int>(std::clamp(int64_t{pending_}+sum/kDetent,int64_t{-3},int64_t{3}));
    last_scroll_=now;
  }
  int Take(Time now,int interval_ms) {
    Expire(now);
    if (!pending_ || (last_hop_!=Time{} &&
        (now<last_hop_ || now-last_hop_<std::chrono::milliseconds(std::clamp(interval_ms,0,1000))))) return 0;
    const int step=pending_>0?1:-1;
    pending_-=step; last_hop_=now;
    return step;
  }
 private:
  void Expire(Time now) {
    if (last_scroll_==Time{} || now<last_scroll_ || now-last_scroll_>=std::chrono::seconds(1)) Clear();
  }
  int remainder_=0,pending_=0;
  Time last_scroll_{},last_hop_{};
};
} // namespace fable2::mouseaim
