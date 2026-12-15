// Camera-only branch of upstream #169, adapted to the existing world hook.
// Camera pose overrides are scoped to a camera-only update.
#pragma once
#include "photo_input.h"
#include "photo_asset_bounds.h"
#include "world_thread.h"
#include "mouse_look.h"
#include <algorithm>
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

// The upstream time setter and theme rebuild are optional generated functions.
// Check the actual dispatch slots instead of calling a missing guest target.
namespace environment_detail {
inline PPCFunc* Mapped(uint8_t* base,uint32_t address) {
  if (!base || uint32_t(address-REX_CODE_BASE)>=REX_CODE_SIZE) return nullptr;
  return REX_LOOKUP_FUNC(base,address);
}
struct Identity {
  uint32_t world=0,timing=0,manager=0,output=0;
  bool operator==(const Identity&) const = default;
};
inline bool Resolve(rex::memory::Memory& mem,Identity& id) {
  uint32_t hub=0,game=0,node=0,probe=0;
  return freeze_detail::ReadWord(mem,0x83496920u,hub) &&
      freeze_detail::Field(mem,hub,12,game) &&
      freeze_detail::Field(mem,game,88,node) &&
      freeze_detail::Field(mem,node,4,id.world) &&
      freeze_detail::Field(mem,id.world,20,id.timing) &&
      freeze_detail::Field(mem,id.world,80,id.manager) &&
      freeze_detail::Field(mem,id.manager,12,id.output) &&
      freeze_detail::Field(mem,id.timing,4,probe) &&
      freeze_detail::Field(mem,id.output,0,probe);
}
inline bool CanSetTime(rex::memory::Memory& mem,uint8_t* base,const Identity& id) {
  return id.timing<=UINT32_MAX-7u && freeze_detail::Writable(mem,id.timing+4u) &&
      Mapped(base,0x8249A790u);
}
inline bool CanRebuild(rex::memory::Memory& mem,uint8_t* base,const Identity& id) {
  uint32_t flags=0;
  return freeze_detail::Field(mem,id.manager,68,flags) && ((flags>>8)&255u)==0 &&
      Mapped(base,0x822BD510u) && Mapped(base,0x8218EB30u);
}
inline bool Matches(rex::memory::Memory& mem,uint64_t epoch,const Identity& id) {
  Identity current{};
  return epoch==worldthread::LoadEpoch() &&
      mouselook::memory_ref().load(std::memory_order_acquire)==&mem &&
      Resolve(mem,current) && id.world==current.world &&
      id.timing==current.timing && id.manager==current.manager;
}
inline bool Rebuild(rex::memory::Memory& mem,PPCContext& ctx,uint8_t* base,
                    const Identity& id,uint64_t epoch) {
  if (!Matches(mem,epoch,id) || !CanRebuild(mem,base,id)) return false;
  auto* light=Mapped(base,0x822BD510u); auto* theme=Mapped(base,0x8218EB30u);
  if (!light || !theme) return false;
  PPCContext scratch=ctx; scratch.r3.u64=id.manager;
  light(scratch,base);
  if (!Matches(mem,epoch,id)) return false;
  scratch=ctx; scratch.r3.u64=id.manager;
  theme(scratch,base);
  return Matches(mem,epoch,id);
}
inline bool SetTime(rex::memory::Memory& mem,PPCContext& ctx,uint8_t* base,
                    const Identity& id,uint64_t epoch,float value) {
  if (!ValidTime(value) || !Matches(mem,epoch,id) || !CanSetTime(mem,base,id)) return false;
  auto* setter=Mapped(base,0x8249A790u);
  if (!setter) return false;
  PPCContext scratch=ctx; scratch.r3.u64=id.timing; scratch.f1.f64=value;
  setter(scratch,base);
  return Matches(mem,epoch,id);
}
struct Lease {
  uint64_t epoch=0,generation=0;
  rex::memory::Memory* mem=nullptr;
  Identity id{};
  std::array<OwnedWord,kThemeFields.size()> fields{};
  OwnedWord time{};
  int applied_minutes=-1;
};
inline Lease lease{};
inline std::mutex lease_mutex;
inline bool SameWorld(const Lease& l,const Identity& id) {
  return l.id.world==id.world && l.id.timing==id.timing && l.id.manager==id.manager;
}
inline bool FieldAddress(const Identity& id,size_t i,uint32_t& addr) {
  const auto offset=16u+16u*kThemeFields[i].index;
  if (id.output<0x10000u || id.output>UINT32_MAX-offset-3u || (id.output&3)) return false;
  addr=id.output+offset; return true;
}
inline void RestoreTheme(Lease& l,const Identity& current) {
  for(size_t i=0;i<l.fields.size();++i) {
    auto& word=l.fields[i];
    uint32_t addr=0,cur=0,value=0;
    if (word.owned && current.output==l.id.output && FieldAddress(current,i,addr) &&
        freeze_detail::Writable(*l.mem,addr) && freeze_detail::ReadWord(*l.mem,addr,cur) &&
        word.Restore(cur,value)) freeze_detail::WriteWord(*l.mem,addr,value);
    word={};
  }
}
inline void RestoreTime(Lease& l,PPCContext& ctx,uint8_t* base,const Identity& current) {
  if (!l.time.owned) return;
  uint32_t cur=0,value=0;
  if (freeze_detail::Field(*l.mem,current.timing,4,cur) &&
      CanSetTime(*l.mem,base,current) && l.time.Restore(cur,value) &&
      ValidTime(std::bit_cast<float>(value))) {
    // Restoring the clock must not depend on the theme manager being ready.
    if (SetTime(*l.mem,ctx,base,current,l.epoch,std::bit_cast<float>(value)))
      Rebuild(*l.mem,ctx,base,current,l.epoch);
  }
  l.time={}; l.applied_minutes=-1;
}
inline bool Current(Lease& l,Identity& current) {
  auto* mem=mouselook::memory_ref().load(std::memory_order_acquire);
  return l.mem && mem==l.mem && l.epoch==worldthread::LoadEpoch() &&
      Resolve(*mem,current) && SameWorld(l,current);
}
inline void RestoreLocked(PPCContext& ctx,uint8_t* base) {
  Identity current{};
  if (Current(lease,current)) {
    RestoreTheme(lease,current);
    RestoreTime(lease,ctx,base,current);
  }
  // On a world load or replaced object, do not write through the old pointer.
  lease={};
}
} // namespace environment_detail

inline void RestorePhotoEnvironment(PPCContext& ctx,uint8_t* base) {
  std::lock_guard lock(environment_detail::lease_mutex);
  environment_detail::RestoreLocked(ctx,base);
}

inline void ApplyPhotoEnvironment(PPCContext& ctx,uint8_t* base,
                                  const FreezeSession::Request& request) {
  using namespace environment_detail;
  std::lock_guard lock(lease_mutex);
  const auto& settings=request.menu.environment;
  auto* mem=mouselook::memory_ref().load(std::memory_order_acquire);
  Identity current{};
  const bool neutral=settings.minutes==-1 &&
      std::all_of(settings.factors.begin(),settings.factors.end(),[](float f){return f==1;});
  if (neutral || !request.active || !ValidEnvironment(settings) || !mem ||
      request.epoch!=worldthread::LoadEpoch() || !Resolve(*mem,current)) {
    RestoreLocked(ctx,base); return;
  }
  if (lease.generation!=request.generation || lease.epoch!=request.epoch ||
      lease.mem!=mem || !SameWorld(lease,current)) {
    RestoreLocked(ctx,base);
    if (request.epoch!=worldthread::LoadEpoch() ||
        mouselook::memory_ref().load(std::memory_order_acquire)!=mem ||
        !Resolve(*mem,current)) return;
    lease.epoch=request.epoch; lease.generation=request.generation;
    lease.mem=mem; lease.id=current;
  }
  if (lease.id.output!=current.output) {
    lease.fields={}; lease.id.output=current.output;
  }
  // Only change time when requested or when the game changed its value.
  uint32_t time_word=0;
  const bool readable=freeze_detail::Field(*mem,current.timing,4,time_word) &&
      ValidTime(std::bit_cast<float>(time_word));
  if (lease.time.owned && readable && time_word!=lease.time.written) {
    lease.time={}; lease.applied_minutes=-1;
  }
  if (settings.minutes!=lease.applied_minutes) {
    RestoreTheme(lease,current);
    if (settings.minutes<0) {
      RestoreTime(lease,ctx,base,current);
    } else if (readable && CanSetTime(*mem,base,current) && CanRebuild(*mem,base,current)) {
      const auto original=lease.time.owned?lease.time.original:time_word;
      if (SetTime(*mem,ctx,base,current,request.epoch,float(settings.minutes)/1440.0f)) {
        uint32_t after=0;
        if (freeze_detail::Field(*mem,current.timing,4,after) && ValidTime(std::bit_cast<float>(after))) {
          lease.time={true,original,after}; lease.applied_minutes=settings.minutes;
          Rebuild(*mem,ctx,base,current,request.epoch);
        } else {
          // The setter did not produce a readable normalized clock. Restore
          // the known original immediately if the object is still the same.
          if (SetTime(*mem,ctx,base,current,request.epoch,std::bit_cast<float>(original)))
            Rebuild(*mem,ctx,base,current,request.epoch);
          lease.time={}; lease.applied_minutes=-1;
        }
      }
    }
    Identity rebuilt{};
    if (!Current(lease,rebuilt)) { lease={}; return; }
    if (rebuilt.output!=current.output) lease.fields={};
    lease.id=current=rebuilt;
  }
  for(size_t i=0;i<lease.fields.size();++i) {
    auto& word=lease.fields[i];
    const float factor=settings.factors[static_cast<unsigned>(kThemeFields[i].channel)];
    if (!NeedsThemeField(word.owned,factor)) continue;
    uint32_t addr=0,cur=0,value=0;
    if (FieldAddress(current,i,addr) && freeze_detail::Writable(*mem,addr) &&
        freeze_detail::ReadWord(*mem,addr,cur) &&
        word.Scale(cur,factor,value))
      freeze_detail::WriteWord(*mem,addr,value);
  }
}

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
  if (!mem || !environment_detail::Mapped(base,0x821F8760u) ||
      !environment_detail::Mapped(base,0x821B9320u) ||
      !freeze_detail::CameraSubsystem(*mem, self, subsystem)) return fail();
  // A scratch context ensures that the original context remains unchanged,
  // whether the camera path succeeds or a subsequent guard refuses it.
  PPCContext scratch = ctx;
  scratch.r3.u64 = subsystem;
  freeze_detail::Call(scratch, base, 0x821F8760u);
  uint32_t cameras, probe;
  if (epoch!=worldthread::LoadEpoch() ||
      mouselook::memory_ref().load(std::memory_order_acquire)!=mem ||
      !freeze_detail::Field(*mem, scratch.r3.u32, 4, cameras) ||
      !freeze_detail::Field(*mem, cameras, 0, probe)) return fail();
  if (!Freeze().Accept(request.generation, worldthread::LoadEpoch(),
                       FreezeSession::Clock::now(), self)) return false;
  if (!request.interactive) SyncPhotoInput();
  if (request.interactive) {
    TickPhotoInput(request.generation, epoch);
    const auto current=Freeze().Get(epoch, FreezeSession::Clock::now());
    if (current.generation != request.generation) return false;
    // Allow up to one second for the owned Lua dispatch to acknowledge,
    // then the requested hold only after success. Input stays isolated.
    if (current.expression.Thaw() || current.expression.phase==ExpressionPhase::Awaiting) return false;
  }
  const auto accepted=Freeze().Get(epoch,FreezeSession::Clock::now());
  if (accepted.generation!=request.generation || !accepted.active) return false;
  ApplyPhotoEnvironment(ctx,base,accepted);
  if (epoch!=worldthread::LoadEpoch() ||
      mouselook::memory_ref().load(std::memory_order_acquire)!=mem ||
      !environment_detail::Mapped(base,0x821B9320u) ||
      !freeze_detail::Field(*mem,cameras,0,probe)) return fail();
  const auto latest=Freeze().Get(epoch,FreezeSession::Clock::now());
  if (latest.generation!=request.generation || !latest.active) return false;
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
