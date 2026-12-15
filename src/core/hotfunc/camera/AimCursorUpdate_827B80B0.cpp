// Hand-tuned wrapper; upstream #183 establishes the ranged cursor ABI and
// native weak-handle release sequence. No raw writes to the handle itself.
#include "fable_2_pch.h"
#include "mouse_aim_runtime.h"
#include "mouse_look.h"
#include <bit>
#include <cstdint>

extern "C" void __imp__AimCursorUpdate_827B80B0(PPCContext& ctx,uint8_t* base);

namespace {
using Memory=rex::memory::Memory;
bool MappedRange(Memory& mem,uint32_t start,uint32_t bytes,bool write) {
  if (!bytes || start<0x10000u || start>UINT32_MAX-(bytes-1)) return false;
  const auto end=start+bytes-1;
  auto* heap=mem.LookupHeap(start);
  if (!heap || mem.LookupHeap(end)!=heap) return false;
  const auto access=heap->QueryRangeAccess(start,end);
  return access==rex::memory::PageAccess::kReadWrite ||
      (!write && access==rex::memory::PageAccess::kReadOnly);
}
bool CursorMapped(Memory& mem,uint32_t self) {
  return self>=0x10000u && !(self&3) && self<=UINT32_MAX-143u && MappedRange(mem,self+32,32,true);
}
uint32_t HighlightedTarget(Memory& mem,uint8_t* base,uint32_t slot) {
  if (!slot || (slot&3) || !MappedRange(mem,slot,8,false)) return 0;
  const auto target=REX_LOAD_U32(slot);
  if (!target || (target&3) || !MappedRange(mem,target,145,false) ||
      !(REX_LOAD_U8(target+144)&0x40)) return 0;
  return target;
}
PPCFunc* MappedFunction(uint8_t* base,uint32_t address) {
  if (!base || uint32_t(address-REX_CODE_BASE)>=REX_CODE_SIZE) return nullptr;
  return REX_LOOKUP_FUNC(base,address);
}
struct GuestFrame {
  GuestFrame(PPCContext& ctx,uint32_t sp,uint8_t* base):ctx(ctx),saved(ctx) {
    REX_STORE_U32(sp,ctx.r1.u32);
    ctx.r1.u64=sp;
  }
  ~GuestFrame() { saved.fpscr=ctx.fpscr; ctx=saved; }
  GuestFrame(const GuestFrame&)=delete;
  GuestFrame& operator=(const GuestFrame&)=delete;
  PPCContext& ctx;
  PPCContext saved;
};
// Native reset sequence from AimTargetingReset_827B5F60, as used by #183.
// Preflight the cursor, target, temporary guest stack and all dispatch slots.
bool ReleaseHighlight(PPCContext& ctx,uint8_t* base,Memory& mem,uint32_t self,
                      uint32_t slot,uint32_t target,uint64_t epoch) {
  namespace ma=fable2::mouseaim;
  constexpr uint32_t kEmptyTag=0x820F1664u;
  auto* worldpos=MappedFunction(base,0x827BB550u);
  auto* assign=MappedFunction(base,0x82978470u);
  auto* release=MappedFunction(base,0x821940C8u);
  if (!worldpos || !assign || !release || (self&15) ||
      !CursorMapped(mem,self) || !MappedRange(mem,self+128,16,true) ||
      !MappedRange(mem,kEmptyTag,4,false) ||
      REX_LOAD_U32(self+60)!=slot || HighlightedTarget(mem,base,slot)!=target ||
      ctx.r1.u32<0x10040u || (ctx.r1.u32&15) ||
      epoch!=fable2::worldthread::LoadEpoch() || !ma::Allowed()) return false;
  const uint32_t sp=ctx.r1.u32-64;
  if (!MappedRange(mem,sp,64,true)) return false;
  GuestFrame frame(ctx,sp,base);
  ctx.r3.u64=target; ctx.r4.u64=0;
  worldpos(ctx,base);
  // Revalidate after the guest call before committing the projected point.
  if (epoch!=fable2::worldthread::LoadEpoch() || !ma::Allowed() ||
      fable2::mouselook::memory_ref().load(std::memory_order_acquire)!=&mem ||
      !CursorMapped(mem,self) || !MappedRange(mem,self+128,16,true) ||
      REX_LOAD_U32(self+60)!=slot || HighlightedTarget(mem,base,slot)!=target ||
      ctx.r1.u32!=sp || !MappedRange(mem,sp,64,true)) return false;
  simde_mm_store_si128(
      (simde__m128i*)REX_RAW_ADDR(self+128),
      simde_mm_shuffle_epi8(simde_mm_load_si128((simde__m128i*)ctx.v1.u8),
                            simde_mm_load_si128((simde__m128i*)VectorMaskL)));
  const uint32_t tmp=sp+16;
  REX_STORE_U32(tmp,kEmptyTag);
  REX_STORE_U32(tmp+4,0);
  ctx.r3.u64=tmp;
  release(ctx,base);
  ctx.r3.u64=self+56; ctx.r4.u64=tmp;
  assign(ctx,base);
  REX_STORE_U32(tmp,kEmptyTag);
  ctx.r3.u64=tmp;
  release(ctx,base);
  return epoch==fable2::worldthread::LoadEpoch() &&
      fable2::mouselook::memory_ref().load(std::memory_order_acquire)==&mem &&
      CursorMapped(mem,self) && REX_LOAD_U32(self+60)==0;
}
bool StickIdle(uint64_t packed) {
  return std::bit_cast<float>(static_cast<uint32_t>(packed>>32))==0.0f &&
      std::bit_cast<float>(static_cast<uint32_t>(packed))==0.0f;
}
}
extern "C" void AimCursorUpdate_827B80B0(PPCContext& ctx,uint8_t* base) {
  namespace ma=fable2::mouseaim;
  // Disabled by default: avoid even the route mutex on the ordinary path.
  if (!ma::Enabled()) { __imp__AimCursorUpdate_827B80B0(ctx,base); return; }
  const uint32_t self=ctx.r3.u32;
  uint32_t search_owner=0;
  bool suppress=false,nudged=false;
  double assist=1;
  float nudge_x=0,nudge_y=0,before_x=0,before_y=0;
  uint64_t nudge_epoch=0,hop_epoch=0;
  uint64_t saved_dir=0,applied_dir=0;
  uint32_t saved_age=0,applied_age=0;
  bool hopped=false;
  auto* mem=fable2::mouselook::memory_ref().load(std::memory_order_acquire);
  if (ma::Allowed() && mem && CursorMapped(*mem,self) && REX_LOAD_U8(self+49)) {
    const auto epoch=fable2::worldthread::LoadEpoch();
    const auto raw=ma::Cursor(epoch,self);
    const auto cfg=ma::GetSettings();
    const auto delta=ma::CursorDelta(raw,ma::Aspect(),cfg.mouse_aim_sens,
                                    cfg.mouse_aim_y_ratio,cfg.mouse_aim_invert_y);
    const uint32_t slot=REX_LOAD_U32(self+60);
    const uint32_t target=slot && cfg.mouse_aim_release?HighlightedTarget(*mem,base,slot):0;
    // The native flick branch uses +232 and the packed direction at +256.
    // Never overwrite an existing controller flick/hold or stick movement.
    const bool hop_allowed=cfg.mouse_aim_release && cfg.mouse_aim_wheel &&
        StickIdle(ctx.r4.u64) && self<=UINT32_MAX-263u &&
        MappedRange(*mem,self+160,4,true) && MappedRange(*mem,self+232,3,true) &&
        MappedRange(*mem,self+256,8,true) && !REX_LOAD_U8(self+232) && !REX_LOAD_U8(self+233);
    const int hop=ma::Hop(epoch,self,target!=0,hop_allowed,cfg.mouse_aim_hop_ms);
    auto decision=hop?ma::PullDecision{}:ma::Pull(epoch,self,slot,target,delta,cfg.mouse_aim_stickiness,
                           cfg.mouse_aim_release,StickIdle(ctx.r4.u64),
                           cfg.mouse_aim_magnet_speed,cfg.mouse_aim_assist);
    const float x=std::bit_cast<float>(REX_LOAD_U32(self+32));
    const float y=std::bit_cast<float>(REX_LOAD_U32(self+36));
    if (std::isfinite(x)&&std::isfinite(y)&&std::abs(x)<=4&&std::abs(y)<=4 &&
        epoch==fable2::worldthread::LoadEpoch() && ma::Allowed() && ma::Current(cfg)) {
      if (hop && hop_allowed && REX_LOAD_U32(self+60)==slot && HighlightedTarget(*mem,base,slot)==target) {
        saved_dir=REX_LOAD_U64(self+256);
        applied_dir=ma::PackStick(hop>0?1.0f:-1.0f,0);
        saved_age=REX_LOAD_U32(self+160);
        applied_age=std::max(saved_age,ma::WheelQueue::kHopAge);
        REX_STORE_U64(self+256,applied_dir);
        REX_STORE_U32(self+160,applied_age);
        REX_STORE_U8(self+232,1);
        hopped=true; hop_epoch=epoch;
        ma::counters.hop_attempts.fetch_add(1,std::memory_order_relaxed);
      }
      if (decision.release) {
        if (ReleaseHighlight(ctx,base,*mem,self,slot,target,epoch))
          ma::counters.release_ok.fetch_add(1,std::memory_order_relaxed);
        else {
          ma::counters.release_failed.fetch_add(1,std::memory_order_relaxed);
          ma::ResetPull(); decision={};
        }
      }
      if (epoch==fable2::worldthread::LoadEpoch() && ma::Allowed() && ma::Current(cfg) &&
          fable2::mouselook::memory_ref().load(std::memory_order_acquire)==mem &&
          CursorMapped(*mem,self) && !REX_LOAD_U32(self+60)) {
        if (ma::Moving(decision.delta)) {
          REX_STORE_U32(self+32,std::bit_cast<uint32_t>(x+decision.delta.x));
          REX_STORE_U32(self+36,std::bit_cast<uint32_t>(y+decision.delta.y));
          ma::counters.cursor_moves.fetch_add(1,std::memory_order_relaxed);
        }
        search_owner=self;
        suppress=decision.suppress;
        assist=decision.scale;
        // Only nudge a previously unhighlighted cursor with no native stick.
        // The native idle threshold is read from a validated guest mapping.
        constexpr uint32_t kIdleEpsilon=0x82099AE0u;
        if (!slot && decision.magnet && StickIdle(ctx.r4.u64) &&
            MappedRange(*mem,kIdleEpsilon,4,false) &&
            ma::NudgeStick(delta.x,delta.y,std::bit_cast<float>(REX_LOAD_U32(kIdleEpsilon)),nudge_x,nudge_y)) {
          before_x=std::bit_cast<float>(REX_LOAD_U32(self+32));
          before_y=std::bit_cast<float>(REX_LOAD_U32(self+36));
          ctx.r4.u64=ma::PackStick(nudge_x,nudge_y);
          nudged=true; suppress=false; nudge_epoch=epoch;
          ma::counters.magnet_nudges.fetch_add(1,std::memory_order_relaxed);
        }
      }
    } else ma::ResetPull();
  } else ma::ResetPull();
  {
    ma::SearchScope search(search_owner,suppress,assist);
    __imp__AimCursorUpdate_827B80B0(ctx,base);
  }
  // Restore only fields still carrying our temporary values; preserve a native
  // age reset or other change made by the original flick re-pick.
  if (hopped && hop_epoch==fable2::worldthread::LoadEpoch() &&
      fable2::mouselook::memory_ref().load(std::memory_order_acquire)==mem &&
      CursorMapped(*mem,self) && MappedRange(*mem,self+160,4,true) &&
      MappedRange(*mem,self+232,3,true) && MappedRange(*mem,self+256,8,true)) {
    if (REX_LOAD_U8(self+232)==1) REX_STORE_U8(self+232,0);
    if (REX_LOAD_U64(self+256)==applied_dir) REX_STORE_U64(self+256,saved_dir);
    if (REX_LOAD_U32(self+160)==applied_age) REX_STORE_U32(self+160,saved_age);
  }
  // A successful pick owns the cursor. Otherwise undo only the small forward
  // displacement contributed by the synthetic stick, not the native clamp.
  if (nudged && nudge_epoch==fable2::worldthread::LoadEpoch() && ma::Allowed() &&
      fable2::mouselook::memory_ref().load(std::memory_order_acquire)==mem &&
      CursorMapped(*mem,self) && !REX_LOAD_U32(self+60)) {
    const float x=std::bit_cast<float>(REX_LOAD_U32(self+32));
    const float y=std::bit_cast<float>(REX_LOAD_U32(self+36));
    const double length=std::hypot(double(nudge_x),double(nudge_y));
    if (length>0 && std::isfinite(x) && std::isfinite(y)) {
      const double ux=nudge_x/length,uy=nudge_y/length;
      const double back=ma::NudgeOvershoot(double(x)-before_x,double(y)-before_y,ux,uy);
      if (back>0) {
        REX_STORE_U32(self+32,std::bit_cast<uint32_t>(static_cast<float>(x-back*ux)));
        REX_STORE_U32(self+36,std::bit_cast<uint32_t>(static_cast<float>(y-back*uy)));
      }
    }
  }
}
