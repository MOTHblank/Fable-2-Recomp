// Photo environment controls and conditional ownership of guest words.
#pragma once
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
namespace fable2::photomode {
enum class EnvironmentChannel : unsigned { Bloom, BloomThreshold, SunBeams, Overlay, Fog, GroundMist, Rain, Snow, Stars, MoonGlare, SunDisc, Count };
inline constexpr auto kEnvironmentCount=static_cast<unsigned>(EnvironmentChannel::Count);
inline constexpr std::array<const char*,kEnvironmentCount> kEnvironmentNames{
  "Bloom", "Bloom threshold", "Sun beams", "Overlay", "Fog", "Ground mist",
  "Rain", "Snow", "Stars", "Moon glare", "Sun disc"
};
struct Environment {
  int minutes=-1; // Game time, or 0..1439.
  std::array<float,kEnvironmentCount> factors{1,1,1,1,1,1,1,1,1,1,1};
};
inline bool ValidEnvironment(const Environment& e) {
  if (e.minutes < -1 || e.minutes >= 1440) return false;
  for (float f:e.factors) if (!std::isfinite(f) || f<0 || f>3) return false;
  return true;
}
inline int StepTime(int minutes,int direction) {
  if (!direction) return minutes;
  // Game -> midnight -> ... -> 23:30 -> Game.
  const int slot=minutes<0?0:1+minutes/30;
  const int next=(slot+(direction>0?1:48))%49;
  return next?30*(next-1):-1;
}
inline bool ValidTime(float t) { return std::isfinite(t) && t>=0 && t<=1; }
struct ThemeField { unsigned index; EnvironmentChannel channel; };
// Verified against upstream #169's theme output layout.
inline constexpr std::array<ThemeField,14> kThemeFields{{
  {35,EnvironmentChannel::Bloom},{34,EnvironmentChannel::BloomThreshold},
  {48,EnvironmentChannel::SunBeams},{43,EnvironmentChannel::Overlay},
  {16,EnvironmentChannel::Fog},{18,EnvironmentChannel::Fog},
  {189,EnvironmentChannel::GroundMist},{74,EnvironmentChannel::Rain},
  {73,EnvironmentChannel::Rain},{71,EnvironmentChannel::Snow},
  {72,EnvironmentChannel::Snow},{70,EnvironmentChannel::Stars},
  {67,EnvironmentChannel::MoonGlare},{94,EnvironmentChannel::SunDisc}
}};
struct OwnedWord {
  bool owned=false;
  uint32_t original=0,written=0;
  // The engine may rebuild the theme between frames. Never restore a stale
  // value over a word that it changed, and never compound multipliers.
  bool Restore(uint32_t current,uint32_t& out) {
    const bool restore=owned && current==written;
    if (restore) out=original;
    owned=false; return restore;
  }
  bool Scale(uint32_t current,float factor,uint32_t& out) {
    if (!std::isfinite(factor) || factor<0 || factor>3) return false;
    const auto baseline=owned && current==written?original:current;
    owned=false;
    const float v=std::bit_cast<float>(baseline);
    if (!std::isfinite(v) || std::abs(v)>1e6f) return false;
    const auto next=std::bit_cast<uint32_t>(v*factor);
    if (factor==1 || next==baseline) {
      out=baseline; return current!=baseline;
    }
    original=baseline; written=next; owned=true;
    out=next; return next!=current;
  }
};
} // namespace fable2::photomode
