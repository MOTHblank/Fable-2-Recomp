// Pure shortcut state machine. The caller serializes access.
#pragma once
#include <array>
#include <bit>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
namespace fable2::photomode {
struct ShortcutButton { std::string_view name; uint16_t bit; };
inline constexpr std::array<ShortcutButton,5> kShortcutButtons{{
  {"L3",0x0040},{"R3",0x0080},{"LB",0x0100},{"RB",0x0200},{"Guide",0x0400}
}};
inline constexpr uint16_t kShortcutMask=0x07c0;
inline bool ValidShortcut(uint16_t mask) {
  return mask==0 || mask==0x0400 || (!(mask & ~kShortcutMask) &&
      !(mask & 0x0400) && std::popcount(mask)==2);
}
inline std::string_view TrimShortcut(std::string_view s) {
  while (!s.empty() && s.front()==' ') s.remove_prefix(1);
  while (!s.empty() && s.back()==' ') s.remove_suffix(1);
  return s;
}
inline std::optional<uint16_t> ParseShortcut(std::string_view s) {
  s=TrimShortcut(s);
  if (s=="Off" || s=="off") return uint16_t{0};
  uint16_t mask=0;
  while (!s.empty()) {
    const auto plus=s.find('+');
    const auto name=TrimShortcut(s.substr(0,plus));
    uint16_t bit=0;
    for (auto b:kShortcutButtons) if (b.name==name) bit=b.bit;
    if (!bit || (mask&bit)) return {};
    mask|=bit;
    if (plus==s.npos) break;
    s.remove_prefix(plus+1);
    if (TrimShortcut(s).empty()) return {};
  }
  if (!mask || !ValidShortcut(mask)) return {};
  return mask;
}
inline std::string ShortcutName(uint16_t mask) {
  if (!mask) return "Off";
  std::string s;
  for (auto b:kShortcutButtons) if (mask&b.bit) {
    if (!s.empty()) s+=" + ";
    s+=b.name;
  }
  return s;
}
class ShortcutGate {
 public:
  using Clock=std::chrono::steady_clock;
  void Configure(uint16_t mask) {
    if (!ValidShortcut(mask)) return;
    mask_=mask; Reset();
  }
  void Reset() { recording_=false; armed_=false; candidate_=0; }
  void Record(Clock::time_point now) {
    Reset(); recording_=true; deadline_=now+std::chrono::seconds(8);
  }
  uint16_t Mask() const { return mask_; }
  bool Recording() const { return recording_; }
  uint64_t RecordedCount() const { return recorded_count_; }
  bool Poll(bool allowed,bool connected,uint16_t buttons,bool neutral,Clock::time_point now) {
    if (!allowed || !connected) { Reset(); return false; }
    if (recording_ && now>=deadline_) { Reset(); return false; }
    if (!armed_) {
      if (neutral) armed_=true;
      return false;
    }
    if (recording_) {
      const uint16_t next=buttons && ValidShortcut(buttons)?buttons:0;
      if (next!=candidate_) { candidate_=next; since_=now; }
      else if (next && now-since_>=std::chrono::milliseconds(350)) { Configure(next); ++recorded_count_; }
      return false;
    }
    if (mask_ && buttons==mask_) {
      armed_=false;
      return true;
    }
    return false;
  }
 private:
  uint16_t mask_=0,candidate_=0;
  uint64_t recorded_count_=0;
  bool recording_=false,armed_=false;
  Clock::time_point deadline_{},since_{};
};
} // namespace fable2::photomode
