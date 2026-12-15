// SDK-independent bounded screenshot scheduling. All callers serialize access.
#pragma once
#include <chrono>
#include <cstdint>
namespace fable2::photomode {
struct ShotSettings {
  int delay_seconds=0, count=1, interval_ms=750;
};
inline bool ValidShot(const ShotSettings& s) {
  return s.delay_seconds>=0 && s.delay_seconds<=10 && s.count>=1 && s.count<=5 &&
      s.interval_ms>=500 && s.interval_ms<=2000;
}
enum class Guide : unsigned { Off, Thirds, Center, Frame, Count };
class ShotPlan {
 public:
  using Clock=std::chrono::steady_clock;
  bool Start(Clock::time_point now,Clock::time_point deadline,ShotSettings settings) {
    if (remaining_ || in_flight_ || !ValidShot(settings)) return false;
    const auto first=now+std::chrono::milliseconds(250)+std::chrono::seconds(settings.delay_seconds);
    if (first+std::chrono::milliseconds((settings.count-1)*settings.interval_ms)>=deadline) return false;
    remaining_=settings.count; interval_=std::chrono::milliseconds(settings.interval_ms);
    due_=first; return true;
  }
  void Cancel() { remaining_=0; in_flight_=false; }
  uint64_t Take(Clock::time_point now,Clock::time_point deadline) {
    if (now>=deadline) { Cancel(); return 0; }
    if (!remaining_ || in_flight_ || now<due_) return 0;
    ++serial_; if (!serial_) ++serial_;
    in_flight_=true; return serial_;
  }
  bool Finish(uint64_t serial,Clock::time_point now,Clock::time_point deadline,bool ok) {
    if (!serial || serial!=serial_ || !in_flight_) return false;
    in_flight_=false;
    if (!ok || now>=deadline || --remaining_==0) { Cancel(); return true; }
    due_=now+interval_; // No catch-up bursts after a slow GPU readback.
    if (due_>=deadline) Cancel();
    return true;
  }
  int Remaining() const { return remaining_; }
  bool InFlight() const { return in_flight_; }
  Clock::time_point Due() const { return due_; }
 private:
  uint64_t serial_=0;
  int remaining_=0;
  bool in_flight_=false;
  Clock::time_point due_{};
  std::chrono::milliseconds interval_{750};
};
} // namespace fable2::photomode
