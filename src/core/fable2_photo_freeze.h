// Camera-only branch of upstream #169, adapted to the existing world hook.
// Camera pose overrides are scoped to a camera-only update.
#pragma once
#include "photo_input.h"
#include "photo_asset_bounds.h"
#include "world_thread.h"
#include "mouse_look.h"
#include <cstring>
#include <bit>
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
// Only camera calls reached through the accepted freeze branch may apply
// overrides. Nested or unrelated guest camera updates remain untouched.
inline thread_local uint64_t camera_generation = 0;
struct CameraPass {
  explicit CameraPass(uint64_t g) : previous(camera_generation) { camera_generation = g; }
  ~CameraPass() { camera_generation = previous; }
  uint64_t previous;
};
struct Anchor {
  uint64_t generation = 0;
  uint32_t camera = 0;
  Pose pose{};
};
inline thread_local Anchor anchor{};

inline bool Writable(rex::memory::Memory& mem, uint32_t address) {
  if (address < 0x10000u || (address & 3) || address > UINT32_MAX - 3u) return false;
  auto* heap = mem.LookupHeap(address);
  return heap && mem.LookupHeap(address + 3u) == heap &&
      heap->QueryRangeAccess(address, address + 3u) == rex::memory::PageAccess::kReadWrite;
}
inline void WriteWord(rex::memory::Memory& mem, uint32_t address, uint32_t word) {
  word = __builtin_bswap32(word);
  std::memcpy(mem.TranslateVirtual<uint8_t*>(address), &word, sizeof(word));
}

struct ScopedPose {
  rex::memory::Memory* mem = nullptr;
  uint32_t camera = 0, vtable = 0;
  uint64_t epoch = 0;
  PoseWords saved{};
  std::array<uint32_t,16> lens_saved{};
  std::array<bool,16> lens_mask{};
  bool applied = false;

  bool Apply(PPCContext& ctx) {
    if (!camera_generation || camera_override_in_progress || !(ctx.r4.u32 & 0xFF)) return false;
    epoch = worldthread::LoadEpoch();
    const auto request = Freeze().Get(epoch, FreezeSession::Clock::now());
    if (request.generation != camera_generation || !request.active || !request.pose_enabled) return false;
    camera = ctx.r3.u32;
    mem = mouselook::memory_ref().load(std::memory_order_acquire);
    if (!mem || camera > UINT32_MAX - kPoseOffsets.back() ||
        !ReadWord(*mem, camera, vtable) || vtable < 0x82000000u || vtable >= 0x84000000u) return false;
    for (size_t i = 0; i < kPoseOffsets.size(); ++i) {
      const uint32_t addr = camera + kPoseOffsets[i];
      if (!Writable(*mem, addr) || !ReadWord(*mem, addr, saved[i])) return false;
    }
    auto f = [&](size_t i) { return std::bit_cast<float>(saved[i]); };
    if (anchor.generation != request.generation) {
      Pose start{{f(2), f(3), f(4)}, {f(9), f(10), f(11), f(12)}};
      Pose checked{};
      if (!AdjustPose(start, {}, checked)) return false;
      anchor = {request.generation, camera, checked};
    }
    if (anchor.camera != camera) return false;
    Pose pose{};
    if (!AdjustPose(anchor.pose, request.adjustment, pose)) return false;
    const auto bits = [](float v) { return std::bit_cast<uint32_t>(v); };
    const auto q = pose.rotation;
    const PoseWords desired{0,0,bits(pose.eye.x),bits(pose.eye.y),bits(pose.eye.z),
      bits(q.x),bits(q.y),bits(q.z),bits(q.w),bits(q.x),bits(q.y),bits(q.z),bits(q.w),
      0,0,bits(1.0f)};
    lens_mask = LensMask(request.lens);
    std::array<uint32_t,16> lens_desired{};
    for (size_t i=0;i<lens_mask.size();++i) {
      if (!lens_mask[i]) continue;
      const uint32_t addr = camera + kLensOffsets[i];
      if (!Writable(*mem,addr) || !ReadWord(*mem,addr,lens_saved[i])) return false;
    }
    if (request.lens.fov != 0)
      lens_desired[0] = lens_desired[1] = bits(request.lens.fov * 0.017453292519943295f);
    if (request.lens.dof == DofMode::Focus) {
      const auto dof = FocusValues(request.lens);
      for (size_t i=0;i<dof.size();++i)
        lens_desired[i+2] = lens_desired[i+8] = bits(dof[i]);
      lens_desired[14] = lens_desired[15] = bits(1.0f);
    }
    camera_override_in_progress = true;
    applied = true;
    for (size_t i = 0; i < kPoseOffsets.size(); ++i)
      WriteWord(*mem, camera + kPoseOffsets[i], desired[i]);
    for (size_t i=0;i<lens_mask.size();++i)
      if (lens_mask[i]) WriteWord(*mem,camera+kLensOffsets[i],lens_desired[i]);
    return true;
  }

  ~ScopedPose() {
    if (!applied) return;
    // Restore only within the same synchronous invocation, never by retaining
    // pointers for a later world. Abort restoration if the object is invalidated.
    uint32_t current = 0;
    bool safe = worldthread::LoadEpoch() == epoch &&
        mouselook::memory_ref().load(std::memory_order_acquire) == mem &&
        ReadWord(*mem, camera, current) && current == vtable;
    if (safe)
      for (uint32_t offset : kPoseOffsets)
        if (!Writable(*mem, camera + offset)) { safe = false; break; }
    if (safe)
      for (size_t i=0;i<lens_mask.size();++i)
        if (lens_mask[i] && !Writable(*mem,camera+kLensOffsets[i])) { safe=false; break; }
    if (safe) {
      for (size_t i = 0; i < kPoseOffsets.size(); ++i)
        WriteWord(*mem, camera + kPoseOffsets[i], saved[i]);
      for (size_t i=0;i<lens_mask.size();++i)
        if (lens_mask[i]) WriteWord(*mem,camera+kLensOffsets[i],lens_saved[i]);
    }
    camera_override_in_progress = false;
  }
  ScopedPose() = default;
  ScopedPose(const ScopedPose&) = delete;
  ScopedPose& operator=(const ScopedPose&) = delete;
};
}  // namespace freeze_detail

// Upstream #169 identifies this byte as the game's SetDrawGUI flag. Scope
// suppression to the existing render invocation; do not leave a persistent
// guest write on menu exit, world changes, or disabled photo mode.
class ScopedHud {
 public:
  ScopedHud() {
    const auto request=Freeze().Get(worldthread::LoadEpoch(),FreezeSession::Clock::now());
    if (!request.active || !request.menu.hide_hud || in_scope_) return;
    mem_=mouselook::memory_ref().load(std::memory_order_acquire);
    if (!mem_ || !freeze_detail::Writable(*mem_,kDrawGui&~3u)) return;
    uint32_t word;
    if (!freeze_detail::ReadWord(*mem_,kDrawGui&~3u,word)) return;
    original_=static_cast<uint8_t>(word>>8);
    if (original_!=1) return; // Only override a known boolean true.
    epoch_=worldthread::LoadEpoch();
    *mem_->TranslateVirtual<uint8_t*>(kDrawGui)=0;
    in_scope_=applied_=true;
  }
  ~ScopedHud() {
    if (!applied_) return;
    if (epoch_==worldthread::LoadEpoch() &&
        mem_==mouselook::memory_ref().load(std::memory_order_acquire) &&
        freeze_detail::Writable(*mem_,kDrawGui&~3u)) {
      auto* flag=mem_->TranslateVirtual<uint8_t*>(kDrawGui);
      if (*flag==0) *flag=original_;
    }
    in_scope_=false;
  }
  ScopedHud(const ScopedHud&)=delete;
  ScopedHud& operator=(const ScopedHud&)=delete;
 private:
  static constexpr uint32_t kDrawGui=0x8331930Eu;
  inline static thread_local bool in_scope_=false;
  rex::memory::Memory* mem_=nullptr;
  uint64_t epoch_=0;
  uint8_t original_=0;
  bool applied_=false;
};

// Upstream #169: world-icons root -> +32 -> +28 -> state byte +68.
// Only suppress a known true byte, and only for a synchronous render call.
// Re-resolve the entire chain before restoration; never retain a guest pointer
// beyond this scope or restore a different world's markers.
class ScopedWorldIcons {
 public:
  ScopedWorldIcons() {
    const auto request=Freeze().Get(worldthread::LoadEpoch(),FreezeSession::Clock::now());
    if (!request.active || !request.menu.hide_world_icons || in_scope_) return;
    mem_=mouselook::memory_ref().load(std::memory_order_acquire);
    if (!mem_ || !Resolve(*mem_,state_) || !freeze_detail::Writable(*mem_,state_+68)) return;
    uint32_t word=0;
    if (!freeze_detail::Field(*mem_,state_,68,word) || (word>>24)!=1) return;
    epoch_=worldthread::LoadEpoch();
    *mem_->TranslateVirtual<uint8_t*>(state_+68)=0;
    in_scope_=applied_=true;
  }
  ~ScopedWorldIcons() {
    if (!applied_) return;
    uint32_t current=0;
    if (epoch_==worldthread::LoadEpoch() &&
        mem_==mouselook::memory_ref().load(std::memory_order_acquire) &&
        Resolve(*mem_,current) && current==state_ &&
        freeze_detail::Writable(*mem_,state_+68)) {
      auto* flag=mem_->TranslateVirtual<uint8_t*>(state_+68);
      if (photoassets::RestoreFlag(1,*flag,true)) *flag=1;
    }
    in_scope_=false;
  }
  ScopedWorldIcons(const ScopedWorldIcons&)=delete;
  ScopedWorldIcons& operator=(const ScopedWorldIcons&)=delete;
 private:
  static bool Resolve(rex::memory::Memory& mem,uint32_t& state) {
    uint32_t a=0,b=0;
    return freeze_detail::ReadWord(mem,0x834968A4u,a) &&
        freeze_detail::Field(mem,a,32,b) && freeze_detail::Field(mem,b,28,state) &&
        state>=0x10000u && !(state&3) && state<=UINT32_MAX-71u;
  }
  inline static thread_local bool in_scope_=false;
  rex::memory::Memory* mem_=nullptr;
  uint32_t state_=0;
  uint64_t epoch_=0;
  bool applied_=false;
};

// Called only by the existing outer world hook, after its Lua service.
// Failure always falls through to the original generated world update.
inline bool TryFreezeWorld(PPCContext& ctx, uint8_t* base) {
  const auto epoch = worldthread::LoadEpoch();
  const auto request = Freeze().Get(epoch, FreezeSession::Clock::now());
  if (!request.generation) { SyncPhotoInput(); return false; }
  auto fail = [&] { Freeze().Cancel(request.generation); SyncPhotoInput(); return false; };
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
  if (!request.interactive) SyncPhotoInput();
  if (request.interactive) {
    TickPhotoInput(request.generation, epoch);
    const auto current=Freeze().Get(epoch, FreezeSession::Clock::now());
    if (current.generation != request.generation) return false;
    // Only an acknowledged, successful expression gets a bounded simulation
    // window. Input stays isolated; normal gameplay camera runs during it.
    if (current.expression.Thaw() || current.expression.phase==ExpressionPhase::Awaiting) return false;
  }
  scratch.r3.u64 = cameras;
  const freeze_detail::CameraPass pass(request.generation);
  freeze_detail::Call(scratch, base, 0x821B9320u);
  return true;
}
}  // namespace fable2::photomode

// One strong camera override, chained with existing generated mid-asm hooks.
extern "C" void CECCameraUpdateFrame_822A47C0(PPCContext& ctx, uint8_t* base) {
  fable2::photomode::freeze_detail::ScopedPose pose;
  pose.Apply(ctx);
  __imp__CECCameraUpdateFrame_822A47C0(ctx, base);
}
