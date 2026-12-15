// Camera-only branch of upstream #169, adapted to the existing world hook.
// No camera fields or other persistent guest settings are modified in this slice.
#pragma once
#include "photo_freeze_session.h"
#include "world_thread.h"
#include "mouse_look.h"
#include <cstring>
#include <rex/ppc/context.h>

namespace fable2::photomode {
namespace freeze_detail {
inline bool ReadWord(rex::memory::Memory& mem, uint32_t address, uint32_t& value) {
  if (address < 0x10000u || (address & 3) || address > UINT32_MAX - 3u) return false;
  auto* heap = mem.LookupHeap(address);
  if (!heap || mem.LookupHeap(address + 3u) != heap) return false;
  const auto access = heap->QueryRangeAccess(address, address + 3u);
  if (access != rex::memory::PageAccess::kReadOnly &&
      access != rex::memory::PageAccess::kReadWrite) return false;
  std::memcpy(&value, mem.TranslateVirtual<const uint8_t*>(address), sizeof(value));
  value = __builtin_bswap32(value);
  return true;
}
inline bool Field(rex::memory::Memory& mem, uint32_t object, uint32_t offset, uint32_t& value) {
  return object >= 0x10000u && !(object & 3) &&
         object <= UINT32_MAX - offset && ReadWord(mem, object + offset, value);
}

// Require exact identity rather than dispatching arbitrary guest virtual
// functions. This is intentionally stricter than upstream's type comparison.
inline bool CameraSubsystem(rex::memory::Memory& mem, uint32_t self, uint32_t& subsystem) {
  uint32_t hub, game, stack, list, head, node, top, vt, flags, probe;
  return ReadWord(mem, 0x83496920u, hub) &&
         Field(mem, hub, 12, game) &&
         Field(mem, game, 128, stack) &&
         Field(mem, stack, 4, list) &&
         Field(mem, list, 4, head) &&
         Field(mem, head, 4, node) && node != head &&
         Field(mem, node, 8, top) && top == self &&
         Field(mem, self, 0, vt) && vt == 0x8200249Cu &&
         Field(mem, game, 256, flags) && (flags >> 24) == 0 &&
         Field(mem, game, 156, subsystem) &&
         Field(mem, subsystem, 0, probe);
}

inline void Call(PPCContext& ctx, uint8_t* base, uint32_t addr) {
  REX_CALL_INDIRECT_FUNC(addr);
}
}  // namespace freeze_detail

// Called only by the existing outer world hook, after its Lua service.
// Failure always falls through to the original generated world update.
inline bool TryFreezeWorld(PPCContext& ctx, uint8_t* base) {
  const auto epoch = worldthread::LoadEpoch();
  const auto request = Freeze().Get(epoch, FreezeSession::Clock::now());
  if (!request.generation) return false;
  auto fail = [&] { Freeze().Cancel(request.generation); return false; };
  const uint32_t self = ctx.r3.u32;
  if (request.world && request.world != self) return fail();
  auto* mem = mouselook::memory_ref().load(std::memory_order_acquire);
  uint32_t subsystem;
  if (!mem || !freeze_detail::CameraSubsystem(*mem, self, subsystem)) return fail();
  // A scratch context ensures that the original context remains unchanged,
  // whether the camera path succeeds or a subsequent guard refuses it.
  PPCContext scratch = ctx;
  scratch.r3.u64 = subsystem;
  freeze_detail::Call(scratch, base, 0x821F8760u);
  uint32_t cameras, probe;
  if (!freeze_detail::Field(*mem, scratch.r3.u32, 4, cameras) ||
      !freeze_detail::Field(*mem, cameras, 0, probe)) return fail();
  if (!Freeze().Accept(request.generation, worldthread::LoadEpoch(),
                       FreezeSession::Clock::now(), self)) return false;
  scratch.r3.u64 = cameras;
  freeze_detail::Call(scratch, base, 0x821B9320u);
  return true;
}
}  // namespace fable2::photomode
