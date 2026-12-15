// Photo lens parameter validation and SDK-independent field layout.
#pragma once
#include <array>
#include <algorithm>
#include <cstddef>
#include <cmath>
#include <cstdint>
namespace fable2::photomode {
enum class DofMode { Game, Off, Focus };
struct Lens {
  float fov = 0;  // degrees; zero preserves game FOV
  DofMode dof = DofMode::Game;
  float focus = 5, range = 2, falloff = 2, strength = 1;
};
inline bool ValidLens(const Lens& l) {
  if (!std::isfinite(l.fov) || (l.fov != 0 && (l.fov < 10 || l.fov > 150))) return false;
  if (l.dof == DofMode::Game || l.dof == DofMode::Off) return true;
  if (l.dof != DofMode::Focus) return false;
  return std::isfinite(l.focus) && l.focus >= 0.05f && l.focus <= 1000 &&
         std::isfinite(l.range) && l.range >= 0 && l.range <= 1000 &&
         std::isfinite(l.falloff) && l.falloff >= 0.01f && l.falloff <= 1000 &&
         std::isfinite(l.strength) && l.strength >= 0 && l.strength <= 1;
}
inline std::array<float,6> FocusValues(const Lens& l) {
  const float near_focus = std::max(0.05f,l.focus-l.range*0.5f);
  const float far_focus = l.focus+l.range*0.5f;
  return {l.strength,l.strength,std::max(0.01f,near_focus-l.falloff),near_focus,far_focus,far_focus+l.falloff};
}
inline constexpr std::array<uint32_t,16> kLensOffsets{
  24,28,32,36,40,44,48,52,56,60,64,68,72,76,80,84
};
// Build a write mask; game mode leaves every DOF word intact. Off only
// zeroes current/target strengths, preserving the game's focus distances.
inline std::array<bool,16> LensMask(const Lens& l) {
  std::array<bool,16> mask{};
  if (l.fov != 0) mask[0] = mask[1] = true;
  if (l.dof == DofMode::Focus) for (std::size_t i=2;i<mask.size();++i) mask[i]=true;
  if (l.dof == DofMode::Off) mask[2]=mask[3]=mask[8]=mask[9]=true;
  return mask;
}
} // namespace fable2::photomode
