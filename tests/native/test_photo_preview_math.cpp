#include "../../src/core/photo_preview_math.h"
#include <cassert>
#include <limits>
using namespace fable2::photomode;
int main() {
  float factor = 1;
  for (int i = 0; i < 20; ++i) factor = StepEnvironmentFactor(factor, 1);
  assert(factor == 3);
  for (int i = 0; i < 20; ++i) factor = StepEnvironmentFactor(factor, -1);
  assert(factor == 1);
  for (int i = 0; i < 10; ++i) factor = StepEnvironmentFactor(factor, -1);
  assert(factor == 0 && StepEnvironmentFactor(factor, -1) == 0);
  assert(StepEnvironmentFactor(3, 1) == 3);
  assert(StepEnvironmentFactor(0.37f, 0) == 0.37f);
  assert(!NeedsThemeField(false, 1));
  assert(NeedsThemeField(true, 1) && NeedsThemeField(false, 0));
  assert(StepCinemaBars(CinemaBars::Off, -1) == CinemaBars::Ratio239);
  assert(StepCinemaBars(CinemaBars::Ratio239, 1) == CinemaBars::Off);
  assert(StepCinemaBars(CinemaBars::Ratio185, 0) == CinemaBars::Ratio185);
  assert(CinemaBarHeight(CinemaBars::Off, 1920, 1080) == 0);
  const float a = CinemaBarHeight(CinemaBars::Ratio185, 1920, 1080);
  const float b = CinemaBarHeight(CinemaBars::Ratio235, 1920, 1080);
  const float c = CinemaBarHeight(CinemaBars::Ratio239, 1920, 1080);
  assert(a > 0 && a < b && b < c && c < 540);
  assert(CinemaBarHeight(CinemaBars::Ratio185, 2560, 1080) == 0);
  assert(CinemaBarHeight(CinemaBars::Ratio239, -1, 1080) == 0);
  assert(CinemaBarHeight(CinemaBars::Ratio239, 1920, std::numeric_limits<float>::infinity()) == 0);
  assert(CinemaBarHeight(CinemaBars::Count, 1920, 1080) == 0);
}
