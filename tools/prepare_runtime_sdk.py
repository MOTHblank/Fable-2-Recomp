"""Apply the source-only runtime fixes to a known-good SDK revision.

No game content is read. Conflicting SDK edits are rejected, not overwritten.
Use --skip-dependencies for patch validation without network/dependency setup.

Accepted SDK states:
  * HEAD at the base pin - a clean SDK checkout; the patches under
    thirdparty/ are applied on top of it, and
  * the repository's explicitly pinned fork with the integrated runtime and
    debug fixes verified from working-tree source files, or
  * any other revision where both original patches reverse-apply cleanly.
"""
import argparse
from pathlib import Path
import subprocess
import sys

# Clean base revision the patches were generated against.
SDK_PIN = "babc769a94be5618010abfd075ed84f3c2bc09f5"
# The repository's current SDK submodule pin integrates the original runtime
# fixes, but vendors libmspack as ordinary files. The old runtime patch
# replaces a *gitlink*, so "git apply --reverse --check" cannot verify the
# whole patch on this fork even when the code is present.
BAKED_SDK_PINS = {
    "41c8a21de849edee119606458c81380e535bbb9e",  # Export mouse-look activity query
    "edde8b6a2c519defaeac24ac6d1e6fe9653cddc9",  # Scoped user-0 input provenance
    "1ea68be76b5b3b151c1dd7eaf404d13bcbb6b0bb",  # Vulkan photo color grade
    "bef4e57acb523707d207185e22a6f4089ab8680c",  # D3D12 photo color grade and overlay exports
    "300551ba6517cd4f609dd69fb9b7c11606135f8a",  # Photo settings menu cursor routing
    "9094b83abbbedd7158c5be280f7fc583052ebc41",  # Independent host camera input
    "0ea66b03d0f0b12d82b40f45bcd743f47eebf2f9",  # D3D12 frame-start sync
    "92ddff153f98b9bdd385bbf72cf0dca9a7cda4b3",  # Original integrated fixes
    "cc5f03dd0488720a0f277412d7c36b63964d5b18",  # Two-controller menu fix
    "8f89aeee12738818ccf8d10b4273f6aa3016d77f",  # Fable input/renderer integration
    "8a60ee22668e499e674abdbd4c4a6926912d9c9b",  # PR #51 graphics effects and save fixes integrated
    "633c0bae58127c0080a356d40bc76dc2169538bd",
    "15f5a3d55941e2955d030073dd7569f90753e292",  # SDK tool exports and ImGui modifier fixes
    "bfca57d54eb041baeaba95f79a9d2dc68feb7dfb",  # Same source tree with upstream SDK history reconciled  # Refined config export serialization
    "58ac0fff6aed5813a867f27febbcfbb97da7e05e",  # Hybrid direct/native mouse routing and input handoff
    "803467dbaab2f7c0a2885d1ffd249511fffc1c14",  # High-resolution scale limits and guest-space alpha coverage
    "eb0fb0a61eace14b85a7180b0c5ef90d4345959b",  # Extended shadow distance material controls
    "9540f310ad4f87813cf3f2cf21ef4de44d0bbdab",  # Stable host frame pacing and corrected presenter pacing telemetry
    "10a5865d0fde9119794b5f6860f0d5edc8dee4ab",  # Mapped read-only host content and corrected Win32 offset I/O
    "3a670a16f583b816f4dafcd765eb9d9f1dbab714",  # Debounced physical mouse ownership for adaptive prompts
    "545b63094bf0e7011c35f2a82bebfb696c3f9d2a",  # Mouse-wheel ownership for adaptive prompts
    "1f2af4a15e8fe8f0a764fdb5fbe148b55c50815a",  # Reset prompt history on device removal/reconnect
    "b7bc6547efe1e14174d58ba2df0bbceda5036cd3",  # Ignore transition-only mouse motion for prompt ownership
}

# When these exact SDK source improvements are committed to our SDK fork,
# do not try to apply the old downstream patches again. Verify each area so
# a partial or edited SDK checkout still fails rather than silently drifting.
BAKED_FOLLOWUP_PINS = {
    "41c8a21de849edee119606458c81380e535bbb9e",  # Export mouse-look activity query
    "edde8b6a2c519defaeac24ac6d1e6fe9653cddc9",  # Scoped user-0 input provenance
    "1ea68be76b5b3b151c1dd7eaf404d13bcbb6b0bb",  # Vulkan photo color grade
    "bef4e57acb523707d207185e22a6f4089ab8680c",  # D3D12 photo color grade and overlay exports
    "300551ba6517cd4f609dd69fb9b7c11606135f8a",  # Photo settings menu cursor routing
    "9094b83abbbedd7158c5be280f7fc583052ebc41",  # Independent host camera input
    "0ea66b03d0f0b12d82b40f45bcd743f47eebf2f9",  # D3D12 frame-start sync
    "8f89aeee12738818ccf8d10b4273f6aa3016d77f",
    "8a60ee22668e499e674abdbd4c4a6926912d9c9b",
    "633c0bae58127c0080a356d40bc76dc2169538bd",
    "15f5a3d55941e2955d030073dd7569f90753e292",  # SDK tool exports and ImGui modifier fixes
    "bfca57d54eb041baeaba95f79a9d2dc68feb7dfb",  # Same source tree with upstream SDK history reconciled
    "58ac0fff6aed5813a867f27febbcfbb97da7e05e",  # Hybrid direct/native mouse routing and input handoff
    "803467dbaab2f7c0a2885d1ffd249511fffc1c14",  # High-resolution scale limits and guest-space alpha coverage
    "eb0fb0a61eace14b85a7180b0c5ef90d4345959b",  # Extended shadow distance material controls
    "9540f310ad4f87813cf3f2cf21ef4de44d0bbdab",  # Stable host frame pacing and corrected presenter pacing telemetry
    "10a5865d0fde9119794b5f6860f0d5edc8dee4ab",  # Mapped read-only host content and corrected Win32 offset I/O
    "3a670a16f583b816f4dafcd765eb9d9f1dbab714",  # Debounced physical mouse ownership for adaptive prompts
    "545b63094bf0e7011c35f2a82bebfb696c3f9d2a",  # Mouse-wheel ownership for adaptive prompts
    "1f2af4a15e8fe8f0a764fdb5fbe148b55c50815a",  # Reset prompt history on device removal/reconnect
    "b7bc6547efe1e14174d58ba2df0bbceda5036cd3",  # Ignore transition-only mouse motion for prompt ownership
}
BAKED_FOLLOWUP_MARKERS = {
    "src/graphics/d3d12/pipeline_cache.cpp": (
        "creation_threads_.size() < creation_thread_needed_count",
        "storage_write_thread_shutdown_ && storage_write_shader_queue_.empty()",
    ),
    "src/ui/d3d12/d3d12_presenter.cpp": (
        "const bool vsync_gate_allows = VsyncPresentGateAllows();",
        "if (!vsync_gate_allows || !GuestVblankPaceAllows())",
    ),
    "src/graphics/graphics_system.cpp": ("REXCVAR_DEFINE_INT32(fast_guest_vblank_hz",),
    "src/input/mnk/mnk_input_driver.cpp": (
        "mnk_mouse_flick_buffer_polls",
        "mnk_direct_mouse",
        "mouse_motion_callback.store(callback",
        "MarkKeyboardPromptDevice",
        "prompt_mouse_accum_x",
        "prompt_mouse_baseline_pending_",
        "OnMouseWheel(rex::ui::MouseEvent& e)",
    ),
    "src/ui/keybinds.cpp": ("kXButton1",),
    "include/rex/input/mnk/mnk_input_driver.h": (
        "using MouseMotionCallback",
        "void OnMouseWheel(rex::ui::MouseEvent& e) override",
        "prompt_mouse_baseline_pending_",
    ),
    "include/rex/input/input_system.h": ("prompt_previous_states_",),
    "src/input/input_system.cpp": (
        "REXCVAR_DEFINE_BOOL(input_prompt_keyboard",
        "active_devices_.Observe(user_index",
        "prompt_previous_states_.erase",
    ),
}

# F6/graphics integration in our writable SDK fork (himdo PR #51 / SDK #4).
# A missing renderer component must fail before a partially updated DLL is built.
GRAPHICS_SDK_PINS = {
    "41c8a21de849edee119606458c81380e535bbb9e",  # Export mouse-look activity query
    "edde8b6a2c519defaeac24ac6d1e6fe9653cddc9",  # Scoped user-0 input provenance
    "1ea68be76b5b3b151c1dd7eaf404d13bcbb6b0bb",  # Vulkan photo color grade
    "bef4e57acb523707d207185e22a6f4089ab8680c",  # D3D12 photo color grade and overlay exports
    "300551ba6517cd4f609dd69fb9b7c11606135f8a",  # Photo settings menu cursor routing
    "9094b83abbbedd7158c5be280f7fc583052ebc41",  # Independent host camera input
    "0ea66b03d0f0b12d82b40f45bcd743f47eebf2f9",  # D3D12 frame-start sync
    "633c0bae58127c0080a356d40bc76dc2169538bd",
    "15f5a3d55941e2955d030073dd7569f90753e292",
    "bfca57d54eb041baeaba95f79a9d2dc68feb7dfb",
    "58ac0fff6aed5813a867f27febbcfbb97da7e05e",  # Hybrid direct/native mouse routing and input handoff
    "803467dbaab2f7c0a2885d1ffd249511fffc1c14",  # High-resolution scale limits and guest-space alpha coverage
    "eb0fb0a61eace14b85a7180b0c5ef90d4345959b",  # Extended shadow distance material controls
    "9540f310ad4f87813cf3f2cf21ef4de44d0bbdab",  # Stable host frame pacing and corrected presenter pacing telemetry
    "10a5865d0fde9119794b5f6860f0d5edc8dee4ab",  # Mapped read-only host content and corrected Win32 offset I/O
    "3a670a16f583b816f4dafcd765eb9d9f1dbab714",  # Debounced physical mouse ownership for adaptive prompts
    "545b63094bf0e7011c35f2a82bebfb696c3f9d2a",  # Mouse-wheel ownership for adaptive prompts
    "1f2af4a15e8fe8f0a764fdb5fbe148b55c50815a",  # Reset prompt history on device removal/reconnect
    "b7bc6547efe1e14174d58ba2df0bbceda5036cd3",  # Ignore transition-only mouse motion for prompt ownership
}
NATIVE_PACING_PINS = {
    "41c8a21de849edee119606458c81380e535bbb9e",  # Export mouse-look activity query
    "edde8b6a2c519defaeac24ac6d1e6fe9653cddc9",  # Scoped user-0 input provenance
    "1ea68be76b5b3b151c1dd7eaf404d13bcbb6b0bb",  # Vulkan photo color grade
    "bef4e57acb523707d207185e22a6f4089ab8680c",  # D3D12 photo color grade and overlay exports
    "300551ba6517cd4f609dd69fb9b7c11606135f8a",  # Photo settings menu cursor routing
    "9094b83abbbedd7158c5be280f7fc583052ebc41",  # Independent host camera input
    "0ea66b03d0f0b12d82b40f45bcd743f47eebf2f9",  # D3D12 frame-start sync
    "9540f310ad4f87813cf3f2cf21ef4de44d0bbdab",
    "10a5865d0fde9119794b5f6860f0d5edc8dee4ab",
    "3a670a16f583b816f4dafcd765eb9d9f1dbab714",
    "545b63094bf0e7011c35f2a82bebfb696c3f9d2a",
    "1f2af4a15e8fe8f0a764fdb5fbe148b55c50815a",
    "b7bc6547efe1e14174d58ba2df0bbceda5036cd3",
}
NATIVE_PACING_MARKERS = {
    "include/rex/graphics/frame_limiter.h": (
        "phase_tolerance",
        "deadline + phase_tolerance",
    ),
    "src/ui/presenter.cpp": (
        "legacy option name is retained for config compatibility",
        "guest_vblank_count_.load(std::memory_order_relaxed)",
    ),
}

NATIVE_IO_PINS = {
    "41c8a21de849edee119606458c81380e535bbb9e",  # Export mouse-look activity query
    "edde8b6a2c519defaeac24ac6d1e6fe9653cddc9",  # Scoped user-0 input provenance
    "1ea68be76b5b3b151c1dd7eaf404d13bcbb6b0bb",  # Vulkan photo color grade
    "bef4e57acb523707d207185e22a6f4089ab8680c",  # D3D12 photo color grade and overlay exports
    "300551ba6517cd4f609dd69fb9b7c11606135f8a",  # Photo settings menu cursor routing
    "9094b83abbbedd7158c5be280f7fc583052ebc41",  # Independent host camera input
    "0ea66b03d0f0b12d82b40f45bcd743f47eebf2f9",  # D3D12 frame-start sync
    "10a5865d0fde9119794b5f6860f0d5edc8dee4ab",
    "3a670a16f583b816f4dafcd765eb9d9f1dbab714",
    "545b63094bf0e7011c35f2a82bebfb696c3f9d2a",
    "1f2af4a15e8fe8f0a764fdb5fbe148b55c50815a",
    "b7bc6547efe1e14174d58ba2df0bbceda5036cd3",
}
NATIVE_IO_MARKERS = {
    "src/filesystem/devices/host_path_file.cpp": (
        "host_path_mapped_reads",
        "entry->device()->is_read_only()",
        "mapped_memory_->data() + byte_offset",
    ),
    "include/rex/filesystem/devices/host_path_file.h": (
        "std::unique_ptr<rex::memory::MappedMemory> mapped_memory_",
    ),
    "src/core/filesystem_win.cpp": (
        "OVERLAPPED overlapped{}",
        "overlapped.OffsetHigh",
    ),
}

GRAPHICS_SDK_MARKERS = {
    "src/ui/overlay/effects_overlay.cpp": ("EffectsDialog", "scene_fx_ao"),
    "src/ui/rex_app.cpp": ("bind_effects_menu", "if (effects_overlay_)"),
    "src/graphics/pipeline/scene_effects.cpp": ("scene_fx_ao", "scene_fx_gi"),
    "src/graphics/d3d12/scene_effects.cpp": ("SceneEffects",),
    "src/graphics/vulkan/scene_effects.cpp": ("SceneEffects",),
    "src/graphics/pipeline/material_shaders.cpp": ("material_shaders_path",),
    "src/core/cvar.cpp": ("LogConfigProblems", "preserved_overrides"),
    "include/rex/cvar.h": ("LogConfigProblems",),
}

# Verify every area affected by the original runtime-fixes patch and the
# dependent debug-exports patch. Check the actual working files, not just HEAD:
# an edited/incomplete SDK checkout must not be treated as fixed.
BAKED_RUNTIME_MARKERS = {
    "include/rex/audio/clocked_audio_sink.h": (
        "class ClockedAudioSink",
        "bool Start()",
        "bool Submit()",
        "void Stop()",
    ),
    "include/rex/audio/sdl/sdl_audio_driver.h": (
        "#include <rex/audio/clocked_audio_sink.h>",
        "bool InitializeDevice()",
        "std::unique_ptr<ClockedAudioSink> silent_sink_",
    ),
    "include/rex/graphics/command_processor.h": (
        "#include <rex/graphics/frame_limiter.h>",
        "#include <rex/graphics/guest_frame_meter.h>",
        "FrameLimiter frame_limiter_",
        "GuestFrameMeter guest_frame_meter_",
    ),
    "include/rex/graphics/frame_limiter.h": ("class FrameLimiter", "void Pace(int frames_per_second)"),
    "include/rex/graphics/guest_frame_meter.h": ("class GuestFrameMeter", "Record(Clock::time_point now)"),
    "src/audio/sdl/sdl_audio_driver.cpp": (
        "if (InitializeDevice()) return true;",
        "std::make_unique<ClockedAudioSink>",
        "if (silent_sink_)",
        "silent_sink_->Stop()",
    ),
    "src/graphics/CMakeLists.txt": ("frame_limiter.cpp",),
    "src/graphics/command_processor.cpp": (
        "REXCVAR_DEFINE_INT32(frame_limit",
        "frame_limiter_.Pace(REXCVAR_GET(frame_limit))",
        "guest_frame_meter_.Record",
        "rex::perf::SetCounter",
        "rex::perf::ResetFrameCounters",
    ),
    "src/graphics/frame_limiter.cpp": (
        "FrameLimiter::~FrameLimiter()",
        "FrameLimiter::WaitUntil",
    ),
    "src/graphics/graphics_system.cpp": (
        "REXCVAR_DEFINE_BOOL(guest_vblank_pacing",
        "REXCVAR_GET(guest_vblank_pacing)",
    ),
    "src/system/CMakeLists.txt": (
        "list(FILTER REXRUNTIME_EXPORT_LINES",
        "rexruntime-d3d12.def",
    ),
    "src/system/rexruntime.def": (
        "?SetCounter@perf@rex",
        "?ResetFrameCounters@perf@rex",
        "?SetIcon@Window@ui@rex",
        "?IncrementCounter@perf@rex",
        "?WriteCsvFrame@perf@rex",
        "?FlushCsv@perf@rex",
        "?GetFlagByName@cvar@rex",
        "?GetRegistry@cvar@rex",
    ),
}

# Public libmspack commit the SDK's broken pin is repointed at.
MSPACK_PIN = "305907723a4e7ab2018e58040059ffb5e77db837"
PATCHES = (
    "rexglue-sdk-runtime-fixes.patch",
    "rexglue-sdk-debug-exports.patch",
)


def fail(message):
    print(f"prepare_runtime_sdk: error: {message}", file=sys.stderr)
    raise SystemExit(1)


def git(source, *args, check=True):
    result = subprocess.run(["git", "-C", str(source), *args],
                            capture_output=True, text=True)
    if check and result.returncode != 0:
        detail = (result.stderr or result.stdout).strip()
        fail(f"git {' '.join(args)} failed (exit {result.returncode}):\n{detail}")
    return result


def patch_state(source, patch):
    """Classify the worktree as 'applied', 'clean', or 'conflict' for a patch."""
    if git(source, "apply", "--reverse", "--check", str(patch), check=False).returncode == 0:
        return "applied"
    if git(source, "apply", "--check", str(patch), check=False).returncode == 0:
        return "clean"
    return "conflict"


def missing_baked_runtime_features(source):
    """Return an actionable list of missing features from the known SDK fork."""
    missing = []
    for relative, markers in BAKED_RUNTIME_MARKERS.items():
        path = source / relative
        try:
            content = path.read_text(encoding="utf-8")
        except (OSError, UnicodeError):
            missing.append(f"{relative} (missing or unreadable)")
            continue
        for marker in markers:
            if marker not in content:
                missing.append(f"{relative}: {marker}")

    # The runtime-fixes patch also changes the libmspack gitlink. The
    # integrated fork has the dependency vendored instead of a submodule.
    if libmspack_mode(source) != "040000":
        missing.append("thirdparty/libmspack (expected vendored SDK sources)")
    return missing


def libmspack_mode(source):
    """Return the mode of thirdparty/libmspack at HEAD ('160000' submodule
    gitlink, '040000' vendored plain files), or None if absent."""
    result = git(source, "ls-tree", "HEAD", "--", "thirdparty/libmspack", check=False)
    if result.returncode != 0 or not result.stdout.strip():
        return None
    return result.stdout.split()[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--skip-dependencies", action="store_true")
    args = parser.parse_args()
    source = args.source.resolve()
    patch_directory = Path(__file__).resolve().parents[1] / "thirdparty"

    if not source.is_dir():
        fail(f"SDK source directory does not exist: {source}")
    if git(source, "rev-parse", "--is-inside-work-tree", check=False).returncode != 0:
        fail(f"{source} is not a git work tree; run "
             "'git submodule update --init thirdparty/rexglue-sdk' from the repo root.")

    head = git(source, "rev-parse", "HEAD", check=False).stdout.strip()
    if not head:
        fail(f"{source} has no commits (empty SDK checkout).")

    # Keep follow-up fixes separate so existing patched SDK checkouts can upgrade.
    states = {}
    for name in PATCHES:
        patch = patch_directory / name
        if not patch.is_file():
            fail(f"patch file is missing: {patch}")
        states[name] = patch_state(source, patch)

    if head == SDK_PIN:
        # Base revision: apply whatever is missing, refuse conflicting edits.
        for name, state in states.items():
            if state == "applied":
                print(f"Already applied: {name}")
            elif state == "clean":
                git(source, "apply", str(patch_directory / name))
                print(f"Applied: {name}")
            else:
                detail = git(source, "apply", "--check",
                             str(patch_directory / name), check=False).stderr.strip()
                fail(f"SDK patch {name} conflicts with local edits:\n{detail}\n"
                     "The SDK work tree is not at a clean accepted revision. Restore it with:\n"
                     f"  git -C {source} checkout -- . && git -C {source} clean -fd")
    elif head in BAKED_SDK_PINS:
        # This exact fork integrates both original patches, but differs from
        # their line-by-line history (including vendored vs gitlink libmspack).
        # Refuse incomplete/locally modified builds instead of bypassing the
        # patch check for every arbitrary revision.
        missing = missing_baked_runtime_features(source)
        if head in ("cc5f03dd0488720a0f277412d7c36b63964d5b18", "8f89aeee12738818ccf8d10b4273f6aa3016d77f", "8a60ee22668e499e674abdbd4c4a6926912d9c9b", "633c0bae58127c0080a356d40bc76dc2169538bd", "15f5a3d55941e2955d030073dd7569f90753e292", "bfca57d54eb041baeaba95f79a9d2dc68feb7dfb"):
            input_path = source / "src/kernel/xam/xam_input.cpp"
            try:
                input_code = input_path.read_text(encoding="utf-8")
            except (OSError, UnicodeError):
                input_code = ""
            if "PrimarySlotRemap" not in input_code:
                missing.append("src/kernel/xam/xam_input.cpp: PrimarySlotRemap")
        if missing:
            fail("the pinned SDK fork is missing expected runtime fixes:\n  "
                 + "\n  ".join(missing)
                 + "\nRestore the missing SDK files before building; no "
                   "automatic reset or checkout was performed.")
        print(f"SDK revision {head} has the integrated runtime and debug fixes (verified).")
    else:
        # Unknown revisions still require both patches to reverse-apply;
        # never accept an unverified SDK tree merely because it has a fork SHA.
        pending = [name for name, state in states.items() if state != "applied"]
        if pending:
            fail(f"unexpected SDK revision {head} with unapplied patches: "
                 f"{', '.join(pending)}.\n"
                 f"Either check out the base revision ({SDK_PIN}) so the patches "
                 f"can be applied, or use a fork revision that bakes them in.\n"
                 f"Restore the base with: git -C {source} checkout {SDK_PIN}")
        print(f"SDK revision {head} already carries all runtime fixes (baked in).")

    if head in BAKED_FOLLOWUP_PINS:
        missing_followups = []
        for relative, markers in BAKED_FOLLOWUP_MARKERS.items():
            try:
                content = (source / relative).read_text(encoding="utf-8")
            except (OSError, UnicodeError):
                missing_followups.append(f"{relative} (missing or unreadable)")
                continue
            for marker in markers:
                if marker not in content:
                    missing_followups.append(f"{relative}: {marker}")
        if missing_followups:
            fail("the Fable-specific SDK integrations are incomplete:\n  "
                 + "\n  ".join(missing_followups))
        print("Fable-specific renderer/input fixes are baked into the SDK (verified).")

    if head in NATIVE_PACING_PINS:
        missing_pacing = []
        for relative, markers in NATIVE_PACING_MARKERS.items():
            try:
                content = (source / relative).read_text(encoding="utf-8")
            except (OSError, UnicodeError):
                missing_pacing.append(f"{relative} (missing or unreadable)")
                continue
            for marker in markers:
                if marker not in content:
                    missing_pacing.append(f"{relative}: {marker}")
        if missing_pacing:
            fail("native frame-pacing SDK integration is incomplete:\n  "
                 + "\n  ".join(missing_pacing))
        print("Native host frame pacing is baked into the SDK (verified).")

    if head in NATIVE_IO_PINS:
        missing_io = []
        for relative, markers in NATIVE_IO_MARKERS.items():
            try:
                content = (source / relative).read_text(encoding="utf-8")
            except (OSError, UnicodeError):
                missing_io.append(f"{relative} (missing or unreadable)")
                continue
            for marker in markers:
                if marker not in content:
                    missing_io.append(f"{relative}: {marker}")
        if missing_io:
            fail("native host-I/O SDK integration is incomplete:\n  "
                 + "\n  ".join(missing_io))
        print("Native mapped host reads and Win32 offset I/O are baked into the SDK (verified).")

    if head in GRAPHICS_SDK_PINS:
        missing_graphics = []
        for relative, markers in GRAPHICS_SDK_MARKERS.items():
            try:
                content = (source / relative).read_text(encoding="utf-8")
            except (OSError, UnicodeError):
                missing_graphics.append(f"{relative} (missing or unreadable)")
                continue
            for marker in markers:
                if marker not in content:
                    missing_graphics.append(f"{relative}: {marker}")
        if missing_graphics:
            fail("graphics SDK port is incomplete:\n  "
                 + "\n  ".join(missing_graphics))
        print("Graphics effects, overlays and config saving integrated (verified).")

    if head in ("9094b83abbbedd7158c5be280f7fc583052ebc41",
                "300551ba6517cd4f609dd69fb9b7c11606135f8a", "bef4e57acb523707d207185e22a6f4089ab8680c", "1ea68be76b5b3b151c1dd7eaf404d13bcbb6b0bb", "edde8b6a2c519defaeac24ac6d1e6fe9653cddc9", "41c8a21de849edee119606458c81380e535bbb9e"):
        for relative, markers in {
            "include/rex/input/input_system.h": ("rex_poll_host_pad",),
            "src/input/input_system.cpp": ("rex_poll_host_pad",),
            "include/rex/input/mnk/mnk_input_driver.h": ("rex_set_host_camera_mouse",),
            "src/input/mnk/mnk_input_driver.cpp": ("rex_set_host_camera_mouse", "host_camera_mouse"),
            "src/system/rexruntime.def": ("rex_poll_host_pad", "rex_set_host_camera_mouse"),
        }.items():
            try:
                body = (source / relative).read_text(encoding="utf-8")
            except (OSError, UnicodeError):
                body = ""
            if not all(marker in body for marker in markers):
                fail(f"host camera SDK integration is incomplete: {relative}")

    if head in ("300551ba6517cd4f609dd69fb9b7c11606135f8a", "bef4e57acb523707d207185e22a6f4089ab8680c", "1ea68be76b5b3b151c1dd7eaf404d13bcbb6b0bb", "edde8b6a2c519defaeac24ac6d1e6fe9653cddc9", "41c8a21de849edee119606458c81380e535bbb9e"):
        for relative in ("include/rex/input/mnk/mnk_input_driver.h",
                         "src/input/mnk/mnk_input_driver.cpp",
                         "src/system/rexruntime.def"):
            try:
                body = (source / relative).read_text(encoding="utf-8")
            except (OSError, UnicodeError):
                body = ""
            if "rex_set_host_camera_menu" not in body:
                fail(f"host camera menu SDK integration is incomplete: {relative}")

    if head in ("bef4e57acb523707d207185e22a6f4089ab8680c", "1ea68be76b5b3b151c1dd7eaf404d13bcbb6b0bb", "edde8b6a2c519defaeac24ac6d1e6fe9653cddc9", "41c8a21de849edee119606458c81380e535bbb9e"):
        for relative, markers in {
            "src/system/rexruntime.def": ("rex_set_swap_color_grade", "?Selectable@ImGui", "?AddCustomRect@ImFontAtlas"),
            "include/rex/ui/color_grade.h": ("SwapColorGrade",),
            "src/ui/color_grade.cpp": ("rex_get_swap_color_grade",),
            "src/graphics/d3d12/command_processor.cpp": ("color_grade_pipeline_", "rex_get_swap_color_grade"),
        }.items():
            try:
                body = (source / relative).read_text(encoding="utf-8")
            except (OSError, UnicodeError):
                body = ""
            if not all(marker in body for marker in markers):
                fail(f"photo color grade SDK integration is incomplete: {relative}")

    if head in ("1ea68be76b5b3b151c1dd7eaf404d13bcbb6b0bb", "edde8b6a2c519defaeac24ac6d1e6fe9653cddc9", "41c8a21de849edee119606458c81380e535bbb9e"):
        for relative, markers in {
            "src/graphics/vulkan/command_processor.cpp": ("swap_grade_pipeline_", "rex_get_swap_color_grade"),
            "src/graphics/vulkan/swap_color_grade_shader.h": ("SwapColorGradeSource", "imageLoad"),
            "src/ui/vulkan/vulkan_device.cpp": ("XE_UI_VULKAN_FEATURE(shaderStorageImageExtendedFormats)",),
        }.items():
            try:
                body = (source / relative).read_text(encoding="utf-8")
            except (OSError, UnicodeError):
                body = ""
            if not all(marker in body for marker in markers):
                fail(f"Vulkan photo color grade SDK integration is incomplete: {relative}")

    if head in ("edde8b6a2c519defaeac24ac6d1e6fe9653cddc9", "41c8a21de849edee119606458c81380e535bbb9e"):
        for relative, markers in {
            "include/rex/input/input_system.h": ("MnkPollSample", "rex_set_mnk_poll_sample"),
            "src/input/input_system.cpp": ("thread_local MnkPollSample*", "rex_set_mnk_poll_sample", "sample->other_active"),
            "src/system/rexruntime.def": ("rex_set_mnk_poll_sample",),
        }.items():
            try:
                body = (source / relative).read_text(encoding="utf-8")
            except (OSError, UnicodeError):
                body = ""
            if not all(marker in body for marker in markers):
                fail(f"ranged aim SDK provenance is incomplete: {relative}")

    if head == "41c8a21de849edee119606458c81380e535bbb9e":
        exports = (source / "src/system/rexruntime.def").read_text(encoding="utf-8")
        if "?IsMouseLookActive@mnk@input@rex@@YA_NXZ" not in exports:
            fail("mouse-look activity SDK export is missing")

    # Keep follow-up fixes idempotent on the pinned checkout and on approved
    # SDK forks which already bake in the original runtime fixes.
    for followup_name in (
        "rexglue-sdk-pipeline-warmup.patch",
        "rexglue-sdk-fable2-performance.patch",
        "rexglue-sdk-mnk-input.patch",
        "rexglue-sdk-direct-mouse.patch",
        "rexglue-sdk-adaptive-prompts.patch",
    ):
        if head in BAKED_FOLLOWUP_PINS:
            continue  # Verified above; never reapply the old downstream diff.
        followup_patch = patch_directory / followup_name
        if not followup_patch.is_file():
            fail(f"SDK patch file is missing: {followup_patch}")
        followup_state = patch_state(source, followup_patch)
        if followup_state == "clean":
            git(source, "apply", str(followup_patch))
            print(f"Applied: {followup_name}")
        elif followup_state == "applied":
            print(f"Already applied: {followup_name}")
        else:
            # Git apply cannot represent partial patch state or tolerate
            # unrelated nearby edits. Apply only full, exact before/after hunks
            # and refuse any unknown contents without cleaning the SDK tree.
            from apply_sdk_followup_patch import apply_exact_hunks
            try:
                action = apply_exact_hunks(source, followup_patch)
            except (ValueError, OSError) as exc:
                detail = git(source, "apply", "--check", str(followup_patch),
                             check=False).stderr.strip()
                fail(f"SDK patch {followup_name} conflicts with local edits:\n"
                     f"{detail}\nStrict recovery refused: {exc}")
            print(f"{'Recovered' if action == 'applied' else 'Already applied'}: {followup_name}")

    if not args.skip_dependencies:
        # libmspack is either a submodule gitlink (base pin and older fork
        # commits) or plain vendored files (newer fork commits). Only the
        # gitlink form needs the index repin + submodule fetch + Windows
        # symlink materialization; the original SDK pin for it is unavailable
        # on its public remote.
        mode = libmspack_mode(source)
        if mode == "160000":
            # git submodule update reads the index, not the patched worktree gitlink.
            git(source, "update-index", "--cacheinfo",
                f"160000,{MSPACK_PIN},thirdparty/libmspack")
        elif mode != "040000":
            fail("thirdparty/libmspack is missing from the SDK tree at HEAD "
                 "(expected a submodule gitlink or vendored files).")
        result = subprocess.run(["git", "-C", str(source), "submodule", "update",
                                 "--init", "--recursive"])
        if result.returncode != 0:
            fail("SDK submodule update failed; a fresh clone needs network "
                 "access to fetch the SDK submodules.")
        if mode == "160000":
            result = subprocess.run([sys.executable,
                                     str(Path(__file__).with_name("prepare_renderer_mspack.py")),
                                     str(source / "thirdparty" / "libmspack")])
            if result.returncode != 0:
                fail("prepare_renderer_mspack.py failed.")
        else:
            # Historical SDK revisions require a fake .git directory for their
            # vendored libmspack initialization check. Our newer SDK fork has
            # removed that faulty check, so avoid creating fake Git metadata.
            if head not in BAKED_FOLLOWUP_PINS:
                marker = source / "thirdparty" / "libmspack" / ".git"
                if not marker.exists():
                    marker.mkdir(parents=True, exist_ok=True)


if __name__ == "__main__":
    main()
