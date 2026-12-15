// SDK-independent photo preview controls and framing.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace fable2::photomode {
inline float StepEnvironmentFactor(float factor, int direction) {
  if (!direction || !std::isfinite(factor)) return factor;
  // Snap menu increments to tenths; the neutral value must be exactly 1.
  return std::clamp((std::round(factor * 10.0f) + (direction > 0 ? 1.0f : -1.0f)) / 10.0f, 0.0f, 3.0f);
}
inline bool NeedsThemeField(bool owned, float factor) {
  return owned || factor != 1.0f;
}
enum class CinemaBars : unsigned { Off, Ratio185, Ratio235, Ratio239, Count };
inline constexpr std::array<const char*,4> kCinemaBarLabels{"Off", "1.85 : 1", "2.35 : 1", "2.39 : 1"};
inline CinemaBars StepCinemaBars(CinemaBars bars, int direction) {
  constexpr auto count = static_cast<unsigned>(CinemaBars::Count);
  const auto i = static_cast<unsigned>(bars);
  if (i >= count) return CinemaBars::Off;
  return static_cast<CinemaBars>((i + (direction > 0 ? 1u : direction < 0 ? count - 1u : 0u)) % count);
}
inline float CinemaBarHeight(CinemaBars bars, float width, float height) {
  constexpr std::array<float,4> ratios{0, 1.85f, 2.35f, 2.39f};
  const auto i = static_cast<unsigned>(bars);
  if (!i || i >= ratios.size() || !std::isfinite(width) || !std::isfinite(height) || width <= 0 || height <= 0) return 0;
  return std::max(0.0f, (height - width / ratios[i]) * 0.5f);
}
} // namespace fable2::photomode
