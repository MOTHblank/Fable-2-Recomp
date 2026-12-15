// Hand-tuned override: guest-user-0 XInput boundary for direct mouse camera input.
//
// The original 11-line wrapper is still executed through its __imp__ symbol.
// After it fills the caller's final merged X_INPUT_STATE, this override adds
// raw mouse displacement to user 0's right stick only. This is intentionally
// AFTER ReXGlue's device merge: its normal MergeInto() selects the larger-
// magnitude stick axis across devices, whereas Direct needs mouse + physical
// stick to add/subtract as one camera input. Users 1-3 remain untouched.
#include "fable_2_pch.h"
#include "mouse_look.h"
#include "photo_input.h"
#include "mouse_aim_runtime.h"

#ifdef FABLE2_REMOTE_CONTROL
extern "C" void Fable2StateProbeObservePad(uint32_t state_ptr);
#endif

#include <rex/cvar.h>
#include <rex/input/input.h>
#include <rex/input/input_system.h>
#include <rex/input/mnk/mnk_input_driver.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

REXCVAR_DECLARE(bool, mouse_direct_look);
REXCVAR_DECLARE(bool, mouse_look);
REXCVAR_DECLARE(int32_t, mouse_look_scale);
REXCVAR_DECLARE(int32_t, mouse_look_scale_y);
REXCVAR_DECLARE(bool, mouse_invert_y);
REXCVAR_DECLARE(int32_t, mouse_deadzone_compensation);

extern "C" void __imp__ProcessAndProcessAndProcess1013_822B2D60(
    PPCContext& ctx, uint8_t* base);

namespace {

// Capture the exact poll made by the guest wrapper, never a second device
// poll. This scope is thread-local in the SDK, so host photo input and other
// guest threads continue to receive the ordinary merged state.
struct ScopedMnkSample {
  explicit ScopedMnkSample(rex::input::MnkPollSample* sample)
      :previous(rex::input::rex_set_mnk_poll_sample(sample)) {}
  ~ScopedMnkSample() { rex::input::rex_set_mnk_poll_sample(previous); }
  ScopedMnkSample(const ScopedMnkSample&)=delete;
  ScopedMnkSample& operator=(const ScopedMnkSample&)=delete;
  rex::input::MnkPollSample* previous;
};

constexpr uint32_t kGamepadOffset =
    offsetof(rex::input::X_INPUT_STATE, gamepad);
constexpr uint32_t kButtonsOffset =
    kGamepadOffset + offsetof(rex::input::X_INPUT_GAMEPAD, buttons);
constexpr uint32_t kLeftTriggerOffset =
    kGamepadOffset + offsetof(rex::input::X_INPUT_GAMEPAD, left_trigger);
constexpr uint32_t kThumbLxOffset =
    kGamepadOffset + offsetof(rex::input::X_INPUT_GAMEPAD, thumb_lx);
constexpr uint32_t kThumbLyOffset =
    kGamepadOffset + offsetof(rex::input::X_INPUT_GAMEPAD, thumb_ly);
constexpr uint32_t kThumbRxOffset =
    kGamepadOffset + offsetof(rex::input::X_INPUT_GAMEPAD, thumb_rx);
constexpr uint32_t kThumbRyOffset =
    kGamepadOffset + offsetof(rex::input::X_INPUT_GAMEPAD, thumb_ry);

static_assert(kButtonsOffset == 4);
static_assert(kLeftTriggerOffset == 6);
static_assert(kThumbLxOffset == 8 && kThumbLyOffset == 10);
static_assert(kThumbRxOffset == 12);
static_assert(kThumbRyOffset == 14);

uint16_t AddMouseAxis(uint16_t raw, float pixels, int32_t units_per_pixel,
                      int32_t deadzone_compensation) {
  const int32_t native_axis =
      static_cast<int32_t>(static_cast<int16_t>(raw));
  const double scaled = std::clamp(
      double(pixels) * double(units_per_pixel), -32767.0, 32767.0);
  int32_t mouse_axis = static_cast<int32_t>(std::lround(scaled));

  // Match ReXGlue's Native-stick mouse mapping: compensation affects only the
  // mouse component, not the physical controller. It remaps non-zero motion
  // from [1..32767] into [deadzone+1..32767], preserving fine relative motion
  // after the game's stick deadzone without adding delayed/flick buffering.
  const int32_t deadzone = std::clamp(deadzone_compensation, 0, 12000);
  if (mouse_axis != 0 && deadzone > 0) {
    const int32_t sign = mouse_axis < 0 ? -1 : 1;
    const int32_t magnitude = std::abs(mouse_axis);
    const int32_t compensated = static_cast<int32_t>(std::lround(
        deadzone + double(magnitude) * double(32767 - deadzone) / 32767.0));
    mouse_axis = sign * std::clamp(compensated, 1, 32767);
  }

  // native_axis is already the final merged user-0 stick value. Add the
  // mouse here so simultaneous physical-stick + mouse motion combines instead
  // of ReXGlue's ordinary larger-magnitude device arbitration.
  const int32_t combined =
      std::clamp(native_axis + mouse_axis, -32768, 32767);
  return static_cast<uint16_t>(static_cast<int16_t>(combined));
}

}  // namespace

extern "C" void ProcessAndProcessAndProcess1013_822B2D60(
    PPCContext& ctx, uint8_t* base) {
  // The existing state-probe override established this ABI at runtime:
  // r3 = guest user index, r4 = X_INPUT_STATE* output buffer.
  const uint32_t user_index = ctx.r3.u32;
  const uint32_t state_ptr = ctx.r4.u32;

  rex::input::MnkPollSample sample{};
  const auto capture_revision=fable2::mouseaim::live_revision.load(std::memory_order_acquire);
  if (user_index==0 && fable2::mouseaim::Enabled()) {
    ScopedMnkSample capture(&sample);
    __imp__ProcessAndProcessAndProcess1013_822B2D60(ctx, base);
  } else {
    __imp__ProcessAndProcessAndProcess1013_822B2D60(ctx, base);
  }

#ifdef FABLE2_REMOTE_CONTROL
  // Preserve the existing debug classifier's final-merged-state observation
  // without including its strong-override header in this translation unit.
  if (state_ptr != 0) {
    Fable2StateProbeObservePad(state_ptr);
  }
#endif

  // Capture the SDK's merged pad before Direct mouse injection. During
  // interactive photo mode, independent SDK host polling drives the camera.
  // Keep the packet number and return code, neutralize only user 0's gamepad.
  if (fable2::photomode::photo_capture_pending.load() &&
      ctx.r3.u32 == 0 && user_index == 0 && state_ptr >= 0x10000u &&
      !(state_ptr & 3) && state_ptr <= UINT32_MAX - 15u) {
    auto* mem = fable2::mouselook::memory_ref().load(std::memory_order_acquire);
    auto* heap = mem ? mem->LookupHeap(state_ptr + kButtonsOffset) : nullptr;
    if (heap && mem->LookupHeap(state_ptr + 15u) == heap &&
        heap->QueryRangeAccess(state_ptr + kButtonsOffset, state_ptr + 15u) ==
            rex::memory::PageAccess::kReadWrite) {
      const fable2::photomode::Pad pad{
          REX_LOAD_U16(state_ptr + kButtonsOffset),
          REX_LOAD_U8(state_ptr + kLeftTriggerOffset),
          REX_LOAD_U8(state_ptr + kLeftTriggerOffset + 1),
          static_cast<int16_t>(REX_LOAD_U16(state_ptr + kThumbLxOffset)),
          static_cast<int16_t>(REX_LOAD_U16(state_ptr + kThumbLyOffset)),
          static_cast<int16_t>(REX_LOAD_U16(state_ptr + kThumbRxOffset)),
          static_cast<int16_t>(REX_LOAD_U16(state_ptr + kThumbRyOffset))};
      if (fable2::photomode::RoutePhotoPad(pad)) {
        if (fable2::mouseaim::Enabled()) fable2::mouseaim::Reset();
        rex::input::mnk::SetDirectMouseEligible(false);
        for (uint32_t offset = kButtonsOffset; offset <= kThumbRyOffset; offset += 2)
          REX_STORE_U16(state_ptr + offset, 0);
        return;
      }
    }
  }

  // XamInputGetState-style success is 0. Direct mouse belongs to guest user 0;
  // all other users must receive the original merged state byte-for-byte.
  if (user_index != 0) return;
  if (ctx.r3.u32 != 0 || state_ptr < 0x10000u || (state_ptr&3) ||
      state_ptr>UINT32_MAX-15u || !REXCVAR_GET(mouse_direct_look) || !REXCVAR_GET(mouse_look)) {
    if (fable2::mouseaim::Enabled()) fable2::mouseaim::Reset();
    return;
  }
  auto* mem=fable2::mouselook::memory_ref().load(std::memory_order_acquire);
  auto* heap=mem?mem->LookupHeap(state_ptr+kButtonsOffset):nullptr;
  if (!heap || mem->LookupHeap(state_ptr+15u)!=heap ||
      heap->QueryRangeAccess(state_ptr+kButtonsOffset,state_ptr+15u)!=rex::memory::PageAccess::kReadWrite) {
    if (fable2::mouseaim::Enabled()) fable2::mouseaim::Reset();
    return;
  }

  // Offsets are derived from the pinned SDK structs above and asserted against
  // the Xbox X_INPUT_STATE ABI, rather than duplicated as unchecked literals.
  const uint16_t buttons = REX_LOAD_U16(state_ptr + kButtonsOffset);
  const uint8_t left_trigger = REX_LOAD_U8(state_ptr + kLeftTriggerOffset);
  constexpr uint8_t kTriggerThreshold = 30;
  const uint16_t special_camera_buttons =
      rex::input::X_INPUT_GAMEPAD_RIGHT_THUMB |
      rex::input::X_INPUT_GAMEPAD_LEFT_SHOULDER;

  if (left_trigger >= kTriggerThreshold ||
      (buttons & special_camera_buttons) != 0) {
    // LT = Look-At / Target Lock, LB = first-person, R3 = View Hero.
    // Those modes keep the SDK's ordinary virtual-stick mapping while active.
    if (fable2::mouseaim::Enabled()) fable2::mouseaim::Reset();
    rex::input::mnk::SetDirectMouseEligible(false);
    return;
  }

  // Direct injection is safe for ordinary gameplay camera states because this
  // is still only a native right-stick value; collision, authored framing and
  // camera constraints remain downstream in the game's own controller.
  rex::input::mnk::SetDirectMouseEligible(true);
  if (fable2::mouseaim::Enabled()) {
    const auto aim_cfg=fable2::mouseaim::GetSettings();
    bool changed=false,detected=false;
    const bool held=(buttons&rex::input::X_INPUT_GAMEPAD_Y)!=0;
    const bool valid_sample=sample.valid && capture_revision==aim_cfg.revision;
    const bool keyboard_aim=valid_sample && sample.keyboard_present &&
        (sample.keyboard_buttons&rex::input::X_INPUT_GAMEPAD_Y)!=0 && !sample.other_active;
    // Detect ranged aiming independently of device ownership. A real pad or
    // injected non-MnK device with meaningful input blocks mouse automation;
    // small analog drift alone does not take over.
    const bool aiming=fable2::mouseaim::PollLive(aim_cfg,fable2::worldthread::LoadEpoch(),
        fable2::mouseaim::Allowed() && valid_sample && fable2::mouseaim::Current(aim_cfg),held,changed,keyboard_aim,&detected);
    if (changed) fable2::mouselook::request_reset();
    if (detected && sample.keyboard_present && fable2::mouseaim::Current(aim_cfg) &&
        aim_cfg.mouse_aim_suppress_keyboard_sticks) {
      // The SDK captured these axes from every non-MnK contributor in the
      // very same poll. Never zero the merged axes or infer WASD from values.
      REX_STORE_U16(state_ptr+kThumbLxOffset,static_cast<uint16_t>(sample.other_lx));
      REX_STORE_U16(state_ptr+kThumbLyOffset,static_cast<uint16_t>(sample.other_ly));
      REX_STORE_U16(state_ptr+kThumbRxOffset,static_cast<uint16_t>(sample.other_rx));
      REX_STORE_U16(state_ptr+kThumbRyOffset,static_cast<uint16_t>(sample.other_ry));
    }
    if ((aiming || detected) && fable2::mouseaim::Current(aim_cfg)) {
      // Prevent raw camera displacement from replaying after aim or takeover.
      fable2::mouselook::request_reset();
      return;
    }
  }

  float mouse_dx = 0.0f;
  float mouse_dy = 0.0f;
  // The game may poll user 0 multiple times before camera update. Present the
  // same raw displacement on every poll; the camera-frame boundary drains it.
  fable2::mouselook::peek_delta(mouse_dx, mouse_dy);
  if (!std::isfinite(mouse_dx) || !std::isfinite(mouse_dy)) {
    fable2::mouselook::request_reset();
    return;
  }

  const int32_t scale_x = REXCVAR_GET(mouse_look_scale);
  const int32_t scale_y = REXCVAR_GET(mouse_look_scale_y);
  const int32_t deadzone = REXCVAR_GET(mouse_deadzone_compensation);
  if (scale_x < 1 || scale_x > 4096 || scale_y < 1 || scale_y > 4096 ||
      deadzone < 0 || deadzone > 12000) {
    return;
  }

  if (mouse_dx == 0.0f && mouse_dy == 0.0f) {
    return;
  }

  const uint16_t native_rx = REX_LOAD_U16(state_ptr + kThumbRxOffset);
  const uint16_t native_ry = REX_LOAD_U16(state_ptr + kThumbRyOffset);
  const int32_t y_scale =
      REXCVAR_GET(mouse_invert_y) ? scale_y : -scale_y;

  const uint16_t injected_rx =
      AddMouseAxis(native_rx, mouse_dx, scale_x, deadzone);
  const uint16_t injected_ry =
      AddMouseAxis(native_ry, mouse_dy, y_scale, deadzone);
  REX_STORE_U16(state_ptr + kThumbRxOffset, injected_rx);
  REX_STORE_U16(state_ptr + kThumbRyOffset, injected_ry);
  fable2::mouselook::record_native_input_sample(
      static_cast<int16_t>(native_rx), static_cast<int16_t>(native_ry),
      static_cast<int16_t>(injected_rx), static_cast<int16_t>(injected_ry),
      mouse_dx, mouse_dy);
  fable2::mouselook::note_native_injection();
}
