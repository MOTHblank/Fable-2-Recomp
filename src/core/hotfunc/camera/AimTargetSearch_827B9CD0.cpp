// Hand-tuned wrapper for upstream #183's sweep suppression.
// Only the matching targeting object inside a synchronous cursor call is affected.
#include "fable_2_pch.h"
#include "mouse_aim_runtime.h"
extern "C" void __imp__AimTargetSearch_827B9CD0(PPCContext& ctx,uint8_t* base);
extern "C" void AimTargetSearch_827B9CD0(PPCContext& ctx,uint8_t* base) {
  namespace ma=fable2::mouseaim;
  if (ma::suppressed_search_owner && ctx.r3.u32==ma::suppressed_search_owner && ma::FrameCurrent(ma::search_stamp)) {
    ma::counters.suppressed_searches.fetch_add(1,std::memory_order_relaxed);
    ctx.r3.u64=0;
    return;
  }
  if (ma::scaled_search_owner && ctx.r3.u32==ma::scaled_search_owner && ma::FrameCurrent(ma::search_stamp) &&
      std::isfinite(ctx.f2.f64) && std::isfinite(ctx.f3.f64)) {
    const float distance=static_cast<float>(ctx.f2.f64*ma::search_scale);
    const float weight=static_cast<float>(ctx.f3.f64*ma::search_scale);
    if (std::isfinite(distance) && std::isfinite(weight)) {
      ctx.f2.f64=distance; ctx.f3.f64=weight;
      ma::counters.scaled_searches.fetch_add(1,std::memory_order_relaxed);
    }
  }
  __imp__AimTargetSearch_827B9CD0(ctx,base);
}
