// fable_2 - ReXGlue Recompiled Project
//
// fable2_config.toml: the recomp's own user config (separate from the ReXGlue
// SDK cvar config fable_2.toml). Look for it next to the exe, create it with
// defaults if missing, parse it, and expose the values via Get().
//
// Growth model: add a member to Values (with its default), read it in Load()
// with one of the Read* helpers, and document the key in the template below.
// Missing keys -> built-in default. Wrong type -> warning + default. Unknown
// sections -> warning. A broken file -> error + dialog + defaults (the game
// still runs), so a hand edit can never wedge the launch.

#include "fable2_config.h"
#include <algorithm>
#include "native_save_snapshots.h"

#include <array>
#include <format>
#include <fstream>
#include <limits>
#include <type_traits>

#include <rex/logging/macros.h>
#include <rex/system.h>

#include <toml++/toml.hpp>

namespace fable2::config {
namespace {

Values g_values;

// Kept in sync with config/fable2_config.toml (staged next to the exe by the
// build); this copy is what a first launch writes out.
const char kTemplate[] =
R"TOML_EOF(# =============================================================================
# fable2_config.toml - Fable 2 recomp user configuration
# =============================================================================
#
# Loaded by fable_2.exe on every launch, from the directory the exe lives in.
# If the file is missing, the game recreates it at startup with these
# defaults (the embedded template in src/core/fable2_config.cpp must stay in sync
# with this file).
#
# - Human-readable TOML: # starts a comment, sections are [bracketed].
# - Missing keys are fine: the game falls back to its built-in defaults.
# - Unknown sections/keys are ignored (a warning is logged for unknown
#   sections), so the file can grow over time without breaking the game.
# - A syntax error does not stop the game: it is logged to logs/, a dialog
#   is shown, and the built-in defaults are used instead.
#
# NOTE: this is the recomp's own config. fable_2.toml (also next to the exe)
# is the ReXGlue SDK cvar config - a different file.
# =============================================================================

[general]
# Bumped when this file's format gains new required structure. The game
# tolerates any version it does not know about.
# Default: 1
config_version = 1

# Keep up to three host-side startup copies of saves/ in save_backups/.
# Symlinks and unsupported entries are never followed. Default: false.
native_save_snapshots = false

# Optional per-snapshot safety ceilings. 0 means no artificial cap; filesystem
# errors such as running out of disk space still fail the pending copy before
# any completed snapshot is promoted.
# Defaults: unlimited
native_save_snapshot_max_mib = 0
native_save_snapshot_max_files = 0

[input]
# Host keyboard/mouse -> guest gamepad map: "Key:Button,Key:Button,..." (one
# line; do not add spaces or newlines inside the string). Key = Windows
# virtual-key name (see README.md, Keyboard controls) or a mouse button
# (LMB/RMB/MMB, or XMB1/XMB2 for the side buttons); Button = A/B/X/Y, LB/RB,
# LT/RT, Up/Down/Left/Right, Pause, Select, L3/R3, StickUp/StickDown/
# StickLeft/StickRight. Empty string disables the keyboard gamepad.
# --keyboard_gamepad_map, REX_* environment variables and fable_2.toml still
# take priority over this value; the F3 console can change it live.
# Default: the built-in layout
#   LMB:X,RMB:Y,MMB:B,Shift:A,E:A,Q:LT,Tab:RB,R:RT,Z:LB,B:B,
#   W:StickUp,S:StickDown,A:StickLeft,D:StickRight,Escape:Pause,M:Select,
#   Up:Up,Down:Down,Left:Left,Right:Right
keyboard_gamepad_map = "LMB:X,RMB:Y,MMB:B,Shift:A,E:A,Q:LT,Tab:RB,R:RT,Z:LB,B:B,W:StickUp,S:StickDown,A:StickLeft,D:StickRight,Escape:Pause,M:Select,Up:Up,Down:Down,Left:Left,Right:Right"

# Controller prompt presentation: "auto" follows the last meaningful physical
# keyboard/mouse or controller input; "keyboard" and "controller" force one.
# Default: "auto"
prompt_mode = "auto"

# Replace GameFace controller icons that have no writable companion text with
# compact host-rendered keycaps. Default: true.
prompt_overlay_fallback = true
# Fine alignment in physical host pixels; range -128..128.
prompt_overlay_offset_x = 0
prompt_overlay_offset_y = 0

# Last-resort title-screen fallback for a baked legacy <a_img> prompt that did
# not consume the early native source rewrite. Default: true.
prompt_legacy_fallback = true
# Fine alignment in physical host pixels; range -128..128.
prompt_legacy_offset_x = 0
prompt_legacy_offset_y = 0

# Map mouse movement to the guest right stick (camera look): sweep to look,
# stop to stop. false disables mouse look entirely.
# Default: true
mouse_look = true

# Hybrid raw mouse input through the game's native camera pipeline.
# On verified ordinary hero-follow frames, raw SDL deltas are added to the
# final merged XINPUT_STATE returned by the game's XamInputGetState wrapper
# for guest user 0. Physical-pad input remains additive; users 1-3 are untouched.
# Collision, authored framing, easing and clamps remain game-owned downstream.
# LT target lock, LB first-person and R3 View Hero temporarily use the SDK's
# ordinary virtual-right-stick mouse path instead. Default: false.
mouse_direct_look = false

# Experimental single-player ranged aim. Requires mouse_direct_look = true
# and a recent native aim-cursor update while guest pad Y is held.
# Controller axes are preserved; keyboard stick bindings are suppressed while aiming.
# Off by default.
mouse_direct_aim = false
mouse_aim_sens = 0.0007
mouse_aim_y_ratio = 1.0
mouse_aim_invert_y = false
# Native highlight release and 150 ms sweep suppression (experimental).
# Disable to retain native stick-only release; stickiness 0..0.5 cursor units.
mouse_aim_release = true
mouse_aim_stickiness = 0.1
# Slow-movement magnetism (0 disables, max 5 cursor units/sec).
mouse_aim_magnet_speed = 0.35
# Native search radius/size weighting for mouse aim (0.5..8, 1 unchanged).
mouse_aim_assist = 1.0
# Wheel up/down hops right/left through native target selection.
mouse_aim_wheel = true
mouse_aim_hop_ms = 100 # minimum interval in ms (0..1000)
# Suppress only keyboard stick bindings while native ranged aim is detected.
mouse_aim_suppress_keyboard_sticks = true

# Mouse-look sensitivity: guest right-stick units per host mouse pixel.
# Both native and direct modes use these units; direct mode skips SDK flick
# buffering/deadzone compensation and feeds the native camera consumer directly.
# Range: 1..4096. Default: 256.
mouse_look_scale = 256

# Vertical sensitivity (independent of horizontal); 1..4096.
mouse_look_scale_y = 256

# Invert vertical mouse movement (false = up moves camera up).
mouse_invert_y = false

# Additional mouse-to-stick deadzone compensation, 0..12000.
# Applies to the mouse component in both Native and Direct modes; physical
# controller axes are never remapped. Leave at 0 unless slow motion is swallowed.
mouse_deadzone_compensation = 0

# Retain fast mouse movement clipped at full right-stick deflection for a
# limited number of additional game input polls. 0 drops excess like the
# original mapping; larger values make fast flicks rotate farther, but may
# keep turning briefly after a flick. 0..12; default 4.
# This does not increase the game's maximum instantaneous turning speed.
mouse_flick_buffer_polls = 4

# Log mode at startup and periodic direct-mode diagnostics (raw motion events,
# camera hook calls, applied and rejected view-buffer updates). Default: false
mouse_look_camera_diag = false

# Dump EVERY 4-byte field of the active camera object (offset 0..260) plus the
# orientation quaternions, once per frame (capped), to the [ml-dump] log. Used
# to find which fields the game's own right-stick look changes. Default: false
mouse_look_camera_dump = false

[patches]
# Toggles for the recomp-level (mid-asm hook) patches, consulted at runtime
# by the hook bodies (src/core/fable2_hooks.cpp) - no rebuild needed.
# Unlock Website Items (mid-asm hooks fable2_hook_website_g1/g1b/grantnew;
# Xenia "Unlock Website Items" by Guy): forces the website-registration gates
# AND the grant-method result in the Guild-chest item getter so the website
# items are granted at save load. false = locked (original).
# Default: true
unlock_website = true

# Unlock Collectors Edition Content (mid-asm hooks fable2_hook_ce_g1/g1b/
# grantavail; Xenia "Unlock Collectors Edition Content" by Guy): forces the
# CE-registration gates AND the grant-method result in the CE-content getter so
# the CE items are granted at save load. false = locked (original).
# Default: true
unlock_ce = true

# Skip Intro Videos (mid-asm hook fable2_hook_skip_intro_videos; just-harry's
# "Skip intro videos" patch from his Unofficial Xenia femtofork): skips the
# Microsoft and Lionhead logo videos at boot. false = videos play (original).
# Default: false
skip_intro_videos = false

# High Tick Rate (Xenia patch by Guy, plus mid-asm hook
# fable2_hook_high_tick_rate_skip_store): doubles the game's LF tick from
# 15 Hz to 30 Hz. Vastly improves in-game UI framerate and input delay.
# Use together with higher_hf_tick_rate. false = original 15 Hz.
# Default: false
high_tick_rate = false

# Higher HF Tick Rate (Xenia patch by Ultra, plus mid-asm hook
# fable2_hook_high_hf_tick_rate_skip_store): doubles the HF tick from 30 Hz to
# 60 Hz. The game expects HF to run at twice LF; with high_tick_rate alone
# both run at 30 Hz and cloth physics misbehaves. Turn this on whenever
# high_tick_rate is on. Requires high_tick_rate: ignored when that is false.
# false = original 30 Hz.
# Default: false
higher_hf_tick_rate = false

# Disable Motion Blur (mid-asm hook fable2_hook_disable_motion_blur): the
# camera's full-screen motion blur amount (what scripts set via Camera.SetBlur)
# is zeroed on its way to the renderer each frame. The camera's own value is
# untouched. The log shows "[motion-blur] game requested ..." the first time
# the game asks for blur. false = blur as in the original game.
# Default: false
disable_motion_blur = false

# Realtime Texture Morphing (mid-asm hook fable2_hook_realtime_texture_morphing):
# the hero's and dog's morphed skin textures are rendered straight into their
# final texture on the GPU (the game's own RealTimeTextureMorphing mode)
# instead of being read back to the CPU and DXT-compressed. This fixes the
# black hero/dog without hero_dog_texture_readback. The textures are stored
# uncompressed, so they use a few MB more memory. See
# plans/hero-dog-realtime-texture-morphing.md. false = original baked mode.
# Default: true
realtime_texture_morphing = true

# Experimental loading-screen band fix: defer the render-loop morph release
# until after Present, when realtime_texture_morphing is enabled.
# Default: false until guest call ordering is validated.
defer_morph_release = false

# Force a CPU readback of the render-to-texture resolve that regenerates the
# hero/dog face+skin texture, so the character does not render black on a
# split-memory host (see plans/hero-dog-texture-readback.md). Approach + the
# guest base 0x12704000 come from just-harry's Unofficial Xenia femtofork for
# Fable II. Seeds the SDK cvar readback_resolve_force_addresses; readback then
# happens only for that resolve, not every frame. Superseded by
# realtime_texture_morphing; only needed (and only effective) with that off.
# false = original black bug.
# Default: false
hero_dog_texture_readback = false

# Dog Fur Depth Bias: the dog's fur is drawn as 15 thin layers over its body
# that rely on exact depth ties in the Xbox 360's 24-bit depth buffer. The PC's
# 32-bit depth breaks those ties at random, which shows as flickering, blocky
# patches on the dog (worse at higher internal resolutions). This gives the fur
# draws (pixel shader 014F8A02DB7B19CA) a small depth bias so the ties pass as
# on the console. Seeds the SDK cvars depth_bias_shader(_units).
# false = no bias (flickering patches).
# Default: true
dog_fur_depth_bias = true

# Experimental near/far sun shadow receiver UV stabilization.
# Correct camera-forward terms before the staged shader constant upload.
# Default: false until validated against the supported GOTY payloads.
shadow_near_receiver_uv = false
shadow_far_receiver_uv = false

# Faster Render Targets (experimental, default Windows D3D12 plugin):
# estimate the height of unclipped draws using the SDK's CPU vertex shader
# interpreter to avoid excess EDRAM ownership transfers. Restart to apply.
# Does not discard depth/stencil transfers. Default: false.
faster_render_targets = false

# Experimental CPU terrain tessellation and skinning memexport. The GPU
# still executes the draw; supported vertex exports can avoid GPU readback.
# D3D12 and Vulkan. Disabled until validated on this fork. Restart to apply.
terrain_tess_cpu = false
skinning_cpu = false

# Experimental D3D12 GPU frame-start synchronization. Wait for previously
# submitted work before opening the next guest frame. May reduce flicker
# but costs throughput when GPU-bound. Default: false. Restart to apply.
gpu_frame_sync = false

[perf]
# NtYieldExecution batching for the hot-function overrides (see
# src/core/hotfunc/hotfunc_yield.h): every Nth guest yield does the real
# SwitchToThread; the others take a compiler fence. The work-loop yield
# was the single biggest cost in the 475 render chain; on multi-core hosts
# the yield is only a politeness hint, so batch it. 1 = original (yield
# every call); 0 = never yield; larger = fewer context switches.
# Default: 4
hotfunc_yield_every = 4

# Native mapped game reads: memory-map read-only game:/d: files and satisfy
# guest reads directly from the host OS page cache. Saves and any writable
# files continue through ordinary file I/O. Disable this if you intentionally
# replace game-content files while the game is running.
# Default: true
native_mapped_game_reads = true

# Prefer the highest-performance CPU class on single-group hybrid Windows
# systems. Restricts the existing process affinity mask at startup; may
# reduce throughput in highly parallel workloads. Restart to apply.
# Default: false (leave OS scheduling unchanged). No effect on Linux.
prefer_performance_cores = false

# Keep refreshing CPU-uploaded GPU memory each frame (SDK clear_memory_page_state).
# false = experimental reliance on GPU memory write tracking, including physical
# allocation invalidation. Default: true, preserving existing behavior.
refresh_gpu_memory_each_frame = true

[photo_mode]
# Opt-in host pad shortcut: Off, Guide, or two of L3/R3/LB/RB joined by +.
# Guide requires the SDK guide_button cvar. Saved runtime changes in
# photo-shortcut.txt override this startup value; remove that file to reset.
gamepad_toggle = "Off"
)TOML_EOF";

std::string_view TypeName(toml::node_type t) {
  return toml::impl::node_type_friendly_names[static_cast<std::size_t>(t)];
}

// Read a typed key from a section. Missing key -> default (silent); the key
// exists but is the wrong kind -> warning + default.
template <typename T>
T Read(const toml::table& section, std::string_view section_name,
       std::string_view key, std::string_view type_name, T default_value) {
  const toml::path key_path{key};
  const auto view = section[key_path];
  if (!view) return default_value;
  if constexpr (std::is_same_v<T, double>) {
    // Accept TOML integers for decimal settings, but not strings or booleans.
    if (view.is_integer() || view.is_floating_point()) {
      if (auto v = view.value<double>()) return *v;
    }
  } else if (auto v = view.value_exact<T>()) {
    return static_cast<T>(*v);
  }
  REXSYS_WARN(
      "[fable2-config] [{}] {}: expected {}, got {}; using built-in default",
      section_name, key, type_name, TypeName(view.type()));
  return default_value;
}

}  // namespace

bool Load(const std::filesystem::path& path) {
  if (!std::filesystem::exists(path)) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
      REXSYS_ERROR("[fable2-config] could not create {}", path.string());
      return false;
    }
    out << kTemplate;
    REXSYS_INFO("[fable2-config] {} not found; created with defaults",
                path.string());
  }

  // toml++ (v3, exceptions on) returns the table directly and throws a
  // toml::parse_error on a broken file.
  toml::table root;
  try {
    root = toml::parse_file(path.native());
  } catch (const toml::parse_error& err) {
    REXSYS_ERROR("[fable2-config] {} failed to parse at line {}, column {}: {}",
                 path.string(), err.source().begin.line, err.source().begin.column,
                 err.description());
    const std::string msg = std::format(
        "fable2_config.toml could not be parsed\n\n"
        "{}\n\n"
        "File: {}\n"
        "The game will continue with built-in defaults. Fix the file (or "
        "delete it to recreate the defaults) and start again.",
        err.description(), path.string());
    rex::ShowSimpleMessageBox(rex::SimpleMessageBoxType::Error, msg);
    return false;
  }

  // Warn about unknown top-level sections (usually a typo or a file written
  // for a newer build).
  static constexpr std::array<std::string_view, 5> kKnownSections = {
      "general", "input", "patches", "perf", "photo_mode"};
  for (const auto& [key, value] : root) {
    const bool known =
        std::ranges::find(kKnownSections, key.str()) != kKnownSections.end();
    if (!known && value.is_table())
      REXSYS_WARN("[fable2-config] unknown section [{}] ignored", key.str());
  }

  Values values;
  const toml::path general_path{"general"};
  const auto general = root[general_path];
  if (general.is_table()) {
    values.config_version = static_cast<int32_t>(
        Read<int64_t>(*general.as_table(), "general", "config_version",
                      "integer", 1));
    values.native_save_snapshots = Read<bool>(
        *general.as_table(), "general", "native_save_snapshots", "boolean",
        values.native_save_snapshots);
    values.native_save_snapshot_max_mib = std::max<int64_t>(
        0, Read<int64_t>(*general.as_table(), "general",
                         "native_save_snapshot_max_mib", "integer",
                         values.native_save_snapshot_max_mib));
    values.native_save_snapshot_max_files = std::max<int64_t>(
        0, Read<int64_t>(*general.as_table(), "general",
                         "native_save_snapshot_max_files", "integer",
                         values.native_save_snapshot_max_files));
  }
  const toml::path input_path{"input"};
  const auto input = root[input_path];
  if (input.is_table()) {
    const toml::table& input_table = *input.as_table();
    values.keyboard_gamepad_map = Read<std::string>(
        input_table, "input", "keyboard_gamepad_map", "string",
        std::string{kDefaultKeyboardGamepadMap});
    values.prompt_mode = Read<std::string>(
        input_table, "input", "prompt_mode", "string", values.prompt_mode);
    values.prompt_overlay_fallback = Read<bool>(
        input_table, "input", "prompt_overlay_fallback", "boolean",
        values.prompt_overlay_fallback);
    values.prompt_overlay_offset_x = static_cast<int32_t>(Read<int64_t>(
        input_table, "input", "prompt_overlay_offset_x", "integer",
        values.prompt_overlay_offset_x));
    values.prompt_overlay_offset_y = static_cast<int32_t>(Read<int64_t>(
        input_table, "input", "prompt_overlay_offset_y", "integer",
        values.prompt_overlay_offset_y));
    values.prompt_legacy_fallback = Read<bool>(
        input_table, "input", "prompt_legacy_fallback", "boolean",
        values.prompt_legacy_fallback);
    values.prompt_legacy_offset_x = static_cast<int32_t>(Read<int64_t>(
        input_table, "input", "prompt_legacy_offset_x", "integer",
        values.prompt_legacy_offset_x));
    values.prompt_legacy_offset_y = static_cast<int32_t>(Read<int64_t>(
        input_table, "input", "prompt_legacy_offset_y", "integer",
        values.prompt_legacy_offset_y));
    // Defaults come from Values itself (single source of truth).
    values.mouse_look =
        Read<bool>(input_table, "input", "mouse_look", "boolean",
                   values.mouse_look);
    values.mouse_direct_look = Read<bool>(
        input_table, "input", "mouse_direct_look", "boolean",
        values.mouse_direct_look);
    values.mouse_direct_aim = Read<bool>(input_table,"input","mouse_direct_aim","boolean",values.mouse_direct_aim);
    values.mouse_aim_sens = Read<double>(input_table,"input","mouse_aim_sens","number",values.mouse_aim_sens);
    values.mouse_aim_y_ratio = Read<double>(input_table,"input","mouse_aim_y_ratio","number",values.mouse_aim_y_ratio);
    values.mouse_aim_invert_y = Read<bool>(input_table,"input","mouse_aim_invert_y","boolean",values.mouse_aim_invert_y);
    values.mouse_aim_release = Read<bool>(input_table,"input","mouse_aim_release","boolean",values.mouse_aim_release);
    values.mouse_aim_stickiness = Read<double>(input_table,"input","mouse_aim_stickiness","number",values.mouse_aim_stickiness);
    values.mouse_aim_magnet_speed = Read<double>(input_table,"input","mouse_aim_magnet_speed","number",values.mouse_aim_magnet_speed);
    values.mouse_aim_assist = Read<double>(input_table,"input","mouse_aim_assist","number",values.mouse_aim_assist);
    values.mouse_aim_wheel = Read<bool>(input_table,"input","mouse_aim_wheel","boolean",values.mouse_aim_wheel);
    values.mouse_aim_hop_ms = static_cast<int32_t>(std::clamp(Read<int64_t>(input_table,"input","mouse_aim_hop_ms","integer",values.mouse_aim_hop_ms),int64_t{0},int64_t{1000}));
    values.mouse_aim_suppress_keyboard_sticks = Read<bool>(input_table,"input","mouse_aim_suppress_keyboard_sticks","boolean",values.mouse_aim_suppress_keyboard_sticks);
    values.mouse_look_scale = static_cast<int32_t>(Read<int64_t>(
        input_table, "input", "mouse_look_scale", "integer",
        values.mouse_look_scale));
    // Keep older single-axis settings symmetric until Y is configured.
    values.mouse_look_scale_y = static_cast<int32_t>(Read<int64_t>(
        input_table, "input", "mouse_look_scale_y", "integer",
        values.mouse_look_scale));
    values.mouse_invert_y = Read<bool>(
        input_table, "input", "mouse_invert_y", "boolean", values.mouse_invert_y);
    values.mouse_deadzone_compensation = static_cast<int32_t>(Read<int64_t>(
        input_table, "input", "mouse_deadzone_compensation", "integer",
        values.mouse_deadzone_compensation));
    values.mouse_flick_buffer_polls = static_cast<int32_t>(Read<int64_t>(
        input_table, "input", "mouse_flick_buffer_polls", "integer",
        values.mouse_flick_buffer_polls));
    values.mouse_look_camera_diag =
        Read<bool>(input_table, "input", "mouse_look_camera_diag", "boolean",
                   values.mouse_look_camera_diag);
    values.mouse_look_camera_dump =
        Read<bool>(input_table, "input", "mouse_look_camera_dump", "boolean",
                   values.mouse_look_camera_dump);
  }
  const toml::path patches_path{"patches"};
  const auto patches = root[patches_path];
  if (patches.is_table()) {
    const toml::table& patches_table = *patches.as_table();
    values.unlock_website = Read<bool>(patches_table, "patches",
                                       "unlock_website", "boolean",
                                       values.unlock_website);
    values.unlock_ce = Read<bool>(patches_table, "patches", "unlock_ce",
                                  "boolean", values.unlock_ce);
    values.skip_intro_videos =
        Read<bool>(patches_table, "patches", "skip_intro_videos", "boolean",
                   values.skip_intro_videos);
    values.high_tick_rate =
        Read<bool>(patches_table, "patches", "high_tick_rate", "boolean",
                   values.high_tick_rate);
    values.higher_hf_tick_rate =
        Read<bool>(patches_table, "patches", "higher_hf_tick_rate", "boolean",
                   values.higher_hf_tick_rate);
    values.disable_motion_blur =
        Read<bool>(patches_table, "patches", "disable_motion_blur", "boolean",
                   values.disable_motion_blur);
    values.realtime_texture_morphing =
        Read<bool>(patches_table, "patches", "realtime_texture_morphing", "boolean",
                   values.realtime_texture_morphing);
    values.defer_morph_release =
        Read<bool>(patches_table, "patches", "defer_morph_release", "boolean",
                   values.defer_morph_release);
    values.hero_dog_texture_readback =
        Read<bool>(patches_table, "patches", "hero_dog_texture_readback", "boolean",
                   values.hero_dog_texture_readback);
    values.dog_fur_depth_bias =
        Read<bool>(patches_table, "patches", "dog_fur_depth_bias", "boolean",
                   values.dog_fur_depth_bias);
    values.shadow_near_receiver_uv =
        Read<bool>(patches_table, "patches", "shadow_near_receiver_uv", "boolean",
                   values.shadow_near_receiver_uv);
    values.shadow_far_receiver_uv =
        Read<bool>(patches_table, "patches", "shadow_far_receiver_uv", "boolean",
                   values.shadow_far_receiver_uv);
    values.faster_render_targets =
        Read<bool>(patches_table, "patches", "faster_render_targets", "boolean",
                   values.faster_render_targets);
    values.terrain_tess_cpu = Read<bool>(patches_table, "patches", "terrain_tess_cpu", "boolean",
                                        values.terrain_tess_cpu);
    values.skinning_cpu = Read<bool>(patches_table, "patches", "skinning_cpu", "boolean",
                                    values.skinning_cpu);
    values.gpu_frame_sync = Read<bool>(patches_table, "patches", "gpu_frame_sync", "boolean",
                                       values.gpu_frame_sync);
  }
  const toml::path perf_path{"perf"};
  const auto perf = root[perf_path];
  if (perf.is_table()) {
    const toml::table& perf_table = *perf.as_table();
    values.hotfunc_yield_every = static_cast<int32_t>(Read<int64_t>(
        perf_table, "perf", "hotfunc_yield_every", "integer",
        values.hotfunc_yield_every));
    values.native_mapped_game_reads = Read<bool>(
        perf_table, "perf", "native_mapped_game_reads", "boolean",
        values.native_mapped_game_reads);
    values.prefer_performance_cores = Read<bool>(
        perf_table, "perf", "prefer_performance_cores", "boolean",
        values.prefer_performance_cores);
    values.refresh_gpu_memory_each_frame = Read<bool>(
        perf_table, "perf", "refresh_gpu_memory_each_frame", "boolean",
        values.refresh_gpu_memory_each_frame);
  }

  const auto photo = root[toml::path{"photo_mode"}];
  if (photo.is_table()) {
    values.photo_gamepad_toggle = Read<std::string>(*photo.as_table(), "photo_mode",
        "gamepad_toggle", "string", values.photo_gamepad_toggle);
  }
  g_values = values;
  if (values.native_save_snapshots) {
    constexpr std::uintmax_t kMiB = 1024ull * 1024ull;
    std::uintmax_t max_bytes = 0;
    if (values.native_save_snapshot_max_mib > 0) {
      const auto mib =
          static_cast<std::uintmax_t>(values.native_save_snapshot_max_mib);
      max_bytes =
          mib > std::numeric_limits<std::uintmax_t>::max() / kMiB
              ? std::numeric_limits<std::uintmax_t>::max()
              : mib * kMiB;
    }
    std::size_t max_files = 0;
    if (values.native_save_snapshot_max_files > 0) {
      const auto files =
          static_cast<std::uintmax_t>(values.native_save_snapshot_max_files);
      max_files = files > std::numeric_limits<std::size_t>::max()
                      ? std::numeric_limits<std::size_t>::max()
                      : static_cast<std::size_t>(files);
    }
    const auto result =
        native_saves::SnapshotAtStartup(path.parent_path(), max_bytes, max_files);
    if (result == native_saves::SnapshotResult::kCreated)
      REXSYS_INFO("[native-saves] startup snapshot created in save_backups/snapshot_1");
    else if (result == native_saves::SnapshotResult::kSkipped)
      REXSYS_WARN("[native-saves] snapshot skipped: configured size/file limit exceeded");
    else if (result == native_saves::SnapshotResult::kFailed)
      REXSYS_WARN("[native-saves] snapshot failed; original saves remain untouched");
  }
  REXSYS_INFO("[fable2-config] loaded {} (config_version={})", path.string(),
              values.config_version);
  return true;
}

const Values& Get() { return g_values; }

const char* DefaultTemplate() { return kTemplate; }

}  // namespace fable2::config
