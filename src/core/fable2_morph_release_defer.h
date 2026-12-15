// Selective port of upstream #188 (913eaa8ff). The release's EDRAM draws
// can clobber the loading-screen frame before Present resolves it.
// Single translation unit: include from main.cpp after the generated header.
#pragma once

#include <rex/ppc/context.h>
#include "fable2_config.h"
#include "morph_release_scope.h"

namespace fable2::morph_release_defer {
inline constexpr uint32_t kReleaseReturnAddress = 0x8236C7E8;

inline void Drain(Scope& scope, PPCContext& ctx, uint8_t* base) {
  auto pending = scope.Take();
  if (!pending) return;
  // Preserve the post-Present caller context, not just r3/r4/LR: the
  // deferred guest call may change other volatile registers and FP mode.
  const PPCContext saved = ctx;
  const auto host_fp = ctx.fpscr.getcsr();
  ctx.r3.u64 = pending->r3;
  ctx.r4.u64 = pending->r4;
  ctx.lr = pending->lr;
  __imp__ProcessAndProcessAndProcess1410_8235E0D8(ctx, base);
  ctx = saved;
  ctx.fpscr.setcsr(host_fp);
}
}  // namespace fable2::morph_release_defer

extern "C" void ProcessAndProcessAndProcess1389_8236C520(PPCContext& ctx,
                                                       uint8_t* base) {
  using namespace fable2::morph_release_defer;
  const auto& cfg = fable2::config::Get();
  // A nested dispatcher must not carry an older release across itself.
  if (auto* outer = Scope::Find(&ctx, base)) Drain(*outer, ctx, base);
  Scope scope(&ctx, base, cfg.realtime_texture_morphing && cfg.defer_morph_release);
  __imp__ProcessAndProcessAndProcess1389_8236C520(ctx, base);
  // Some dispatcher paths may not present. Do not retain guest pointers
  // beyond this invocation; execute the original release before returning.
  Drain(scope, ctx, base);
}

extern "C" void ProcessAndProcessAndProcess1410_8235E0D8(PPCContext& ctx,
                                                       uint8_t* base) {
  using namespace fable2::morph_release_defer;
  if (auto* scope = Scope::Find(&ctx, base)) {
    if (uint32_t(ctx.lr) == kReleaseReturnAddress &&
        scope->Defer({ctx.r3.u64, ctx.r4.u64, ctx.lr})) {
      return;
    }
    // Preserve ordering if another release arrives before Present.
    Drain(*scope, ctx, base);
  }
  __imp__ProcessAndProcessAndProcess1410_8235E0D8(ctx, base);
}

extern "C" void ProcessAndProcessAndProcess1265_82B69488(PPCContext& ctx,
                                                       uint8_t* base) {
  __imp__ProcessAndProcessAndProcess1265_82B69488(ctx, base);
  if (auto* scope = fable2::morph_release_defer::Scope::Find(&ctx, base)) {
    fable2::morph_release_defer::Drain(*scope, ctx, base);
  }
}
