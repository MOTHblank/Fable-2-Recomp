// Pure session settings and strict developer-console value validation.
#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <string_view>
namespace fable2::mouseaim {
struct Settings {
  bool mouse_direct_aim=false;
  double mouse_aim_sens=0.0007,mouse_aim_y_ratio=1;
  bool mouse_aim_invert_y=false,mouse_aim_release=true;
  double mouse_aim_stickiness=0.1,mouse_aim_magnet_speed=0.35,mouse_aim_assist=1;
  bool mouse_aim_wheel=true;
  int32_t mouse_aim_hop_ms=100;
  bool mouse_aim_suppress_keyboard_sticks=true;
  uint64_t revision=0;
};
inline bool ReadToggle(std::string_view text,bool& out) {
  if (text=="on" || text=="true" || text=="1") { out=true; return true; }
  if (text=="off" || text=="false" || text=="0") { out=false; return true; }
  return false;
}
template<class T> bool ReadBounded(std::string_view text,T lo,T hi,T& out) {
  if (text.empty()) return false;
  T value{};
  const auto result=std::from_chars(text.data(),text.data()+text.size(),value);
  if (result.ec!=std::errc{} || result.ptr!=text.data()+text.size() ||
      !std::isfinite(value) || value<lo || value>hi) return false;
  out=value;
  return true;
}
inline bool SetSetting(Settings& s,std::string_view key,std::string_view value) {
  if (key=="enabled") return ReadToggle(value,s.mouse_direct_aim);
  if (key=="sens") return ReadBounded(value,0.00001,0.01,s.mouse_aim_sens);
  if (key=="yratio") return ReadBounded(value,0.1,4.0,s.mouse_aim_y_ratio);
  if (key=="invert") return ReadToggle(value,s.mouse_aim_invert_y);
  if (key=="release") return ReadToggle(value,s.mouse_aim_release);
  if (key=="sticky") return ReadBounded(value,0.0,0.5,s.mouse_aim_stickiness);
  if (key=="magnet") return ReadBounded(value,0.0,5.0,s.mouse_aim_magnet_speed);
  if (key=="assist") return ReadBounded(value,0.5,8.0,s.mouse_aim_assist);
  if (key=="wheel") return ReadToggle(value,s.mouse_aim_wheel);
  if (key=="hopms") return ReadBounded(value,int32_t{0},int32_t{1000},s.mouse_aim_hop_ms);
  if (key=="suppress") return ReadToggle(value,s.mouse_aim_suppress_keyboard_sticks);
  return false;
}
} // namespace fable2::mouseaim
