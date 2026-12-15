// Title-specific eligibility, shared by the guest pad and cursor boundaries.
#pragma once
#include "mouse_aim_route.h"
#include "fable2_config.h"
#include "photo_input.h"
#include <rex/cvar.h>
REXCVAR_DECLARE(bool, mouse_direct_look);
REXCVAR_DECLARE(bool, mouse_look);
REXCVAR_DECLARE(bool, skipHash);
namespace fable2::mouseaim {
inline bool Allowed() {
  return config::Get().mouse_direct_aim && REXCVAR_GET(mouse_direct_look) &&
      REXCVAR_GET(mouse_look) && !REXCVAR_GET(skipHash) &&
      photomode::photo_focused.load() && !photomode::photo_capture_pending.load() &&
      !photomode::photo_raw_active.load();
}
using AspectSource=float(*)();
inline std::atomic<AspectSource> aspect_source{nullptr};
inline float Aspect() {
  const auto fn=aspect_source.load();
  return fn?fn():0.0f;
}
} // namespace fable2::mouseaim
