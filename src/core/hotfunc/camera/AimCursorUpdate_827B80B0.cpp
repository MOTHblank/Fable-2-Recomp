// Hand-tuned wrapper; upstream #183 establishes r3=targeting object,
// +32/+36=cursor, +49=aiming byte, +60=highlight slot. Leave target
// handles, r4 stick input and guest clamping entirely game-owned.
#include "fable_2_pch.h"
#include "mouse_aim_runtime.h"
#include "mouse_look.h"
#include <bit>
#include <cstdint>

extern "C" void __imp__AimCursorUpdate_827B80B0(PPCContext& ctx,uint8_t* base);

namespace {
bool CursorMapped(uint32_t self) {
  if (self<0x10000u || (self&3) || self>UINT32_MAX-63u) return false;
  auto* mem=fable2::mouselook::memory_ref().load(std::memory_order_acquire);
  auto* heap=mem?mem->LookupHeap(self+32):nullptr;
  return heap && mem->LookupHeap(self+63)==heap &&
      heap->QueryRangeAccess(self+32,self+63)==rex::memory::PageAccess::kReadWrite;
}
}
extern "C" void AimCursorUpdate_827B80B0(PPCContext& ctx,uint8_t* base) {
  namespace ma=fable2::mouseaim;
  const uint32_t self=ctx.r3.u32;
  if (ma::Allowed() && CursorMapped(self) && REX_LOAD_U8(self+49)) {
    const auto epoch=fable2::worldthread::LoadEpoch();
    const auto raw=ma::Cursor(epoch,self);
    // The original re-projects highlighted targets each tick. Until the
    // upstream release logic is ported, discard mouse motion on highlights.
    if ((raw.x!=0 || raw.y!=0) && !REX_LOAD_U32(self+60) &&
        epoch==fable2::worldthread::LoadEpoch() && ma::Allowed()) {
      const auto& cfg=fable2::config::Get();
      const auto delta=ma::CursorDelta(raw,ma::Aspect(),cfg.mouse_aim_sens,
                                      cfg.mouse_aim_y_ratio,cfg.mouse_aim_invert_y);
      const float x=std::bit_cast<float>(REX_LOAD_U32(self+32));
      const float y=std::bit_cast<float>(REX_LOAD_U32(self+36));
      if (std::isfinite(x)&&std::isfinite(y)&&std::abs(x)<=4&&std::abs(y)<=4) {
        REX_STORE_U32(self+32,std::bit_cast<uint32_t>(x+delta.x));
        REX_STORE_U32(self+36,std::bit_cast<uint32_t>(y+delta.y));
      }
    }
  }
  __imp__AimCursorUpdate_827B80B0(ctx,base);
}
