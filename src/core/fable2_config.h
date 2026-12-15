// fable_2 - ReXGlue Recompiled Project
//
// Recomp user configuration (fable2_config.toml), separate from the ReXGlue
// SDK cvar config (fable_2.toml). Loaded once at startup from next to the
// exe; created with defaults if missing.

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace fable2::config {

// Default host keyboard -> guest gamepad map (see src/input/keyboard_gamepad.h).
// It lives here, in the config layer, so the mapping is editable in
// fable2_config.toml instead of being baked into the binary; the
// keyboard_gamepad_map cvar itself defaults to empty and is seeded from
// here at startup (see Fable2App::OnPostInitLogging).
inline constexpr std::string_view kDefaultKeyboardGamepadMap =
    "LMB:X,RMB:Y,MMB:B,Shift:A,E:A,"
    "Q:LT,Tab:RB,R:RT,Z:LB,B:B,"
    "W:StickUp,S:StickDown,A:StickLeft,D:StickRight,"
    "Escape:Pause,M:Select,"
    "Up:Up,Down:Down,Left:Left,Right:Right";

// Parsed values from fable2_config.toml. To add a setting:
//   1. Add a member here with its built-in default.
//   2. Read it in Load() below (ReadInt/ReadBool/ReadString helpers).
//   3. Document the key in the template (DefaultTemplate /
//      config/fable2_config.toml - keep the two in sync).
// Missing keys keep their defaults; wrong types log a warning and keep the
// default, so the file can grow without breaking the game.
struct Values {
  // [general]
  int32_t config_version = 1;
  // Host-side startup snapshots of saves/, opt-in; up to three generations.
  bool native_save_snapshots = false;
  // Optional safety ceilings for one snapshot. 0 = no artificial limit.
  int64_t native_save_snapshot_max_mib = 0;
  int64_t native_save_snapshot_max_files = 0;
  // [input]
  std::string keyboard_gamepad_map{std::string{kDefaultKeyboardGamepadMap}};
  // Adaptive Xbox -> keyboard/mouse UI. "auto" follows the last meaningful
  // physical device; "keyboard" / "controller" force one presentation.
  std::string prompt_mode{"auto"};
  // Host keycap fallback is used only when GameFace exposes controller artwork
  // without a writable text representation.
  bool prompt_overlay_fallback = true;
  int32_t prompt_overlay_offset_x = 0;
  int32_t prompt_overlay_offset_y = 0;
  // Last-resort title UITextPrompt cover when the native source rewrite was
  // too late to reach its already-built inline sprite layout.
  bool prompt_legacy_fallback = true;
  int32_t prompt_legacy_offset_x = 0;
  int32_t prompt_legacy_offset_y = 0;
  // Keep in sync with the cvar defaults in main.cpp (mouse_look,
  // mouse_look_scale); the cvar keeps its compiled default as a fallback so
  // an empty/missing config can never wedge input.
  bool mouse_look = true;
  bool mouse_direct_look = false;  // Opt-in raw mouse -> native camera input.
  // Experimental single-player ranged reticle route, requires Direct look.
  bool mouse_direct_aim = false;
  double mouse_aim_sens = 0.0007;
  double mouse_aim_y_ratio = 1.0;
  bool mouse_aim_invert_y = false;
  bool mouse_aim_release = true;
  double mouse_aim_stickiness = 0.1;
  double mouse_aim_magnet_speed = 0.35;
  double mouse_aim_assist = 1.0;
  bool mouse_aim_wheel = true;
  int32_t mouse_aim_hop_ms = 100;
  bool mouse_aim_suppress_keyboard_sticks = true;
  // Both modes keep the game's right-stick camera pipeline authoritative.
  // Direct mode adds raw deltas to guest user 0's final merged XINPUT_STATE
  // at the XamInputGetState boundary; fallback lets the SDK synthesize it.
  // Sensitivity is guest stick units per host mouse pixel (1..4096).
  int32_t mouse_look_scale = 256;
  int32_t mouse_look_scale_y = 256;
  bool mouse_invert_y = false;
  // Mouse-only threshold remap used by both Native and Direct modes.
  int32_t mouse_deadzone_compensation = 0;
  // Delayed remainder is intentionally Native-only.
  int32_t mouse_flick_buffer_polls = 4;
  // Log route/classification counters plus [mouse-native] correlation records
  // that pair each guest-user-0 RX/RY injection with the next hero-camera
  // resolution. Off by default.
  bool mouse_look_camera_diag = false;
  // Legacy deep camera/controller field dump retained for reverse engineering
  // the native pipeline. It never modifies camera state. Off by default.
  bool mouse_look_camera_dump = false;
  // [patches] - toggles for the recomp-level (mid-asm hook) patches. The
  // hook bodies consult these at runtime (src/core/fable2_hooks.cpp), so a patch
  // can be A/B'd with no rebuild. high_tick_rate / higher_hf_tick_rate also
  // drive the guest-image data writes in src/core/fable2_patches.cpp.
  // Unlock the Guild-chest items that were obtainable from the (now-dead)
  // Fable 2 website. Forces both the registration gates and the grant-method
  // result in GuildChest_GetWebsiteItem_8256E368 (hooks
  // fable2_hook_website_g1/g1b/grantnew in src/core/fable2_hooks.cpp).
  bool unlock_website = true;
  // Unlock the Collectors Edition chest content. Forces both the
  // registration gates and the grant-method result in
  // GuildChest_GetCEContent_824B3528 (hooks fable2_hook_ce_g1/g1b/grantavail
  // in src/core/fable2_hooks.cpp).
  bool unlock_ce = true;
  // Skip the Microsoft and Lionhead logo videos at boot (just-harry's "Skip
  // intro videos"; hook fable2_hook_skip_intro_videos in
  // src/core/fable2_hooks.cpp). false = original.
  bool skip_intro_videos = false;
  // [patches] high_tick_rate: LF tick 15 -> 30 Hz (Xenia "High Tick Rate" by
  // Guy; data write in src/core/fable2_patches.cpp + hook
  // fable2_hook_high_tick_rate_skip_store). false = original.
  bool high_tick_rate = false;
  // [patches] higher_hf_tick_rate: HF tick 30 -> 60 Hz (Xenia "Higher HF Tick
  // Rate" by Ultra; data write in src/core/fable2_patches.cpp + hook
  // fable2_hook_high_hf_tick_rate_skip_store). Requires high_tick_rate.
  bool higher_hf_tick_rate = false;
  // [patches] disable_motion_blur: zero the full-screen motion blur amount the
  // camera passes to the renderer (hook fable2_hook_disable_motion_blur in
  // src/core/fable2_hooks.cpp). false = original.
  bool disable_motion_blur = false;
  // [patches] realtime_texture_morphing: build the hero/dog morphed skin
  // textures on the GPU (the game's own RealTimeTextureMorphing mode) instead
  // of CPU-compressing a resolved scratch texture, so they are not black on a
  // split-memory host (hook fable2_hook_realtime_texture_morphing in
  // src/core/fable2_hooks.cpp; plans/hero-dog-realtime-texture-morphing.md).
  // Replaces hero_dog_texture_readback. false = original.
  bool realtime_texture_morphing = true;
  // Experimental upstream #188: move render-loop morph release after Present.
  bool defer_morph_release = false;
  // Force a CPU readback of the render-to-texture resolve that (re)generates
  // the hero/dog face+skin texture, so the character does not render black on
  // a split-memory host (see plans/hero-dog-texture-readback.md). Approach + the
  // guest base 0x12704000 come from just-harry's Unofficial Xenia femtofork for
  // Fable II. This seeds the SDK cvar readback_resolve_force_addresses in
  // Fable2App; readback then happens only for that resolve, not every frame.
  // Superseded by realtime_texture_morphing (only takes effect with that off).
  bool hero_dog_texture_readback = false;
  // Give the dog's shell-fur layers (pixel shader 014F8A02DB7B19CA) a small
  // extra depth bias so they don't Z-fight with the body and with each other.
  // The fur relies on exact depth ties in the Xbox 360's 24-bit float depth
  // buffer (greater-or-equal test); the host's 32-bit depth breaks those ties
  // at random, which shows as flickering patches on the dog. Seeds the SDK
  // cvars depth_bias_shader(_units) in Fable2App. false = no bias.
  bool dog_fur_depth_bias = true;
  bool shadow_near_receiver_uv = false;
  bool shadow_far_receiver_uv = false;
  // Opt-in CPU draw-extent estimation for the default D3D12 plugin.
  bool faster_render_targets = false;
  // Experimental CPU memexport paths for known Fable II shaders.
  bool terrain_tess_cpu = false;
  bool skinning_cpu = false;
  // Optional D3D12 wait for previous GPU submissions at guest frame start.
  bool gpu_frame_sync = false;
  // [perf] - hot-function override tuning.
  // hotfunc_yield_every: NtYieldExecution batching factor for the hotfunc
  // overrides (see src/core/hotfunc/hotfunc_yield.h). Every Nth call does
  // the real SwitchToThread; the others take a compiler fence. 1 =
  // original (yield every call), 0 = never yield. Larger = fewer context
  // switches, less frequent CPU rotation to other guest threads.
  int32_t hotfunc_yield_every = 4;
  // Map immutable game:/d: host files and serve guest reads from the OS page
  // cache via memcpy instead of one host file syscall per read.
  bool native_mapped_game_reads = true;
  // Optional Windows hybrid-CPU affinity restriction at startup.
  bool prefer_performance_cores = false;
  // Retain the per-frame GPU memory refresh safety net until validated.
  bool refresh_gpu_memory_each_frame = true;
  // [photo_mode] Opt-in merged host pad shortcut; Off by default.
  std::string photo_gamepad_toggle{"Off"};
};

// Load the config from `path`.
//   - File missing  -> writes the default template, then parses it (returns
//                      true).
//   - Parse failure -> logs the error, shows a dialog, falls back to the
//                      in-memory defaults (returns false).
// Unknown top-level sections log a warning; everything is otherwise ignored.
// Safe to call only after the SDK logging is initialized (OnPostInitLogging).
bool Load(const std::filesystem::path& path);

// Parsed values (in-memory defaults until Load() succeeds).
const Values& Get();

// The default template written when the file is missing. Must match
// config/fable2_config.toml in the repo (staged next to the exe by the build).
const char* DefaultTemplate();

}  // namespace fable2::config
