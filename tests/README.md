# Source-only tests

From the repository root:

```cmd
python tools/generate_game_versions.py --check
python -m unittest discover -s tests -p test_*.py
dotnet run --project tests/Fable2.Launcher.ConfigTests -c Release
tests\run_native_tests.cmd
```

Python tests also cover Debug/Release SDK staging with synthetic
files, including failure when Debug DLLs or import libraries are missing.
Manifest staging tests cover byte-preserving merges, CRLF, idempotence,
and safe failure when replacing a staged manifest.
The native runner needs a VS x64 developer shell with Clang and the patched
SDK source. An optional first argument selects that source tree. It checks
audio pacing, host FPS limiting (including 144), FPS metering and the version
catalogue/content guards in compatible and both single-edition configurations.
Test executables go under `out/tests`; no game files or audio/GPU device are
needed. Original XEX paths can optionally be passed to the native verifier,
and a dump path to the launcher tests, for local checks. Never commit these inputs.

World-thread Lua contract tests check the named world hook, the runtime scope,
render-side request publication, and one-shot console scripts. In-game tests
must cover F5, repeated commands, old-save migration, alt-tab and load cycles.

The main-loop frame-time window test uses synthetic timestamps to check
five-second reporting, 1% lows, worst intervals, hitches, and clock edges.

The performance-core mask test uses synthetic CPU topologies to verify
highest-class selection, existing affinity restrictions, uniform CPUs,
invalid topology and the highest logical CPU bit. It does not exercise
Windows CPU-set enumeration or process-affinity APIs.

The morph-release scope test checks context and thread isolation, disabled and
nested scopes, 64-bit argument preservation, and one-shot pending consumption.
It does not exercise guest call semantics or rendering.

The shadow receiver math test covers UV-only correction, idempotence, reversed
forward direction, and rejection of nonfinite, degenerate or incompatible
projections without changing the input matrix.

The frame-capture PNG test compiles the SDK-independent encoder with Clang or
GCC and decodes its output with Python zlib, checking pixels and CRCs for short,
exact-limit and multi-block deflate streams. It skips if no compiler is available.

Photo freeze session tests cover duration bounds, expiry, load-epoch changes,
world identity changes, cancellation and stale request rejection. The experimental
host console command `photo freeze [1..30 seconds]` requests a camera-only world
update; `photo off` cancels and `photo status` reports request state. It requires a
loaded world and verified XEX, is off by default, and does not implement free-camera
movement or input capture. Test in-game only with a disposable save: verify normal
updates on exit, expiry, menus and reloads, and Lua command completion while frozen.

Experimental photo camera: after `photo freeze 30`, use
`photo pose 2 4 1 15 -10 0` (right/forward/up in metres, yaw/pitch/roll in
degrees, relative to the first render camera), or `photo reset`. The pose is
applied only inside the accepted camera-only pass, then the original fields are
restored before returning. Rendering the derived pose, the render-camera flag,
and guest ABI remain unverified in-game. No persistent camera pointer is used
for restoration. The native math test covers axes, rotated movement, bounds,
invalid quaternions, nonfinite inputs and request lifetime.

Interactive photo mode (experimental): `photo fly 30` starts a bounded session
with the SDK's user-0 merged pad. Left stick / mapped WASD move, right stick /
raw relative mouse look, triggers move vertically (default Q/R), L3 boosts,
Start / mapped Escape exits. Entry waits for neutral input; exit drains held
input for at most 500 ms. Other guest users are untouched. `photo hotkeys on`
enables the Windows F8 toggle for this run; F8 and F10 are reserved in the legacy map.
Focus loss cancels interactive sessions, and stale pad samples stop movement.
The existing console-only freeze remains available. The initial guest-poll implementation has been superseded by independent
host polling below. It deliberately does not add a second host input driver. The input test exercises motion, deadzones, entry/exit,
stale samples, focus loss and interactive-session isolation.

Interactive camera now polls merged SDK host devices independently of guest
XamInputGetState and takes raw relative mouse displacement once per world
step. The SDK route is restored on exit/focus loss, and poll failure cancels
the session. Use `photo lens 60 game`, `photo lens 35 off`, or
`photo lens 50 focus 5 2 2 0.8` (FOV degrees, focus distance, range,
falloff and strength). `photo lens 0 game` restores default lens behavior.
The original guest lens fields are scoped to each camera call and restored
with the camera pose. The native lens test covers masks, focus math, session
reset, nonfinite mouse input and frame-rate-independent raw displacement.
Full game rendering and SDK Windows builds still require local validation.

The interactive native photo panel opens on entry. F8 (opt-in via
`photo hotkeys on`) toggles the session; F10 or Back toggles the panel.
F6 remains the SDK graphics-effects shortcut. D-pad/mapped arrows select
and adjust; A activates; mouse +/- buttons edit values. Fly closes the panel
and waits for neutral controls before movement resumes. HUD visibility is
experimental: the upstream DrawGUI flag is scoped around the original render
call and restored if the same loaded world remains valid. It does not yet
hide world icons separately. The panel uses the existing ImGui font and host
style; game fonts, icon assets and capture controls are future batches.
Native menu tests exercise edge detection, navigation, settings, movement
isolation, reset and stale generation rejection. Windows integration and the
visual effect of HUD suppression require in-game testing.

Pending world-thread Lua work cancels interactive photo sessions before normal
simulation resumes; it never leaves the player in the menu with input isolated.

Photo presentation uses the player's original BFT bitmap fonts and compatible
ARGB/DXT5 controller prompt textures from the GUI banks (pristine .orig when
both original banks are available, so headers and texture data stay matched).
It ships no game assets, uses the pinned ImGui 1.92 atlas, and
falls back to built-in text/labelled controls if files are missing or compressed
formats are unsupported. Only bounded raw formats are enabled in this port;
Lionhead's custom compressed icon codec was added in the subsequent batch. The native bounds
test checks size/range limits and conditional byte restoration. The separate
World markers toggle (`photo icons on/off`) uses the upstream state chain and
restores only the same validated object's flag after the render call. Reset
restores both visibility choices. Real game content and renderer validation
are required to confirm fonts, icons, marker suppression and final layout.

Photo color controls now target the optional upstream D3D12 post-gamma compute
pass (Vulkan unchanged). Eight presets plus strength, exposure, saturation,
contrast, gamma and warmth are session-local. The grade clears on expiry,
focus loss and exit. Example: `photo grade 3 1 1 1 1 1 0` (Sepia). The
Lionhead compressed icon path now decodes to bounded linear RGBA, rejects
truncated or mismatched inputs and falls back to labels on failure. Synthetic
codec tests cover raw BC3 and rejected payloads; actual Huffman GUI banks,
GPU shader behavior, and full Windows builds need local validation.

Photo capture: F12, controller X, or Take photo schedules a screenshot in
an active interactive session. `photo shot 2 3 750` schedules a 2-second timer
and three frames separated by at least 750 ms; `photo shot cancel` cancels
remaining captures. All plans expire with the freeze session, no catch-up
bursts or concurrent readbacks. The UI performs one blocking SDK capture per
due frame; the presenter returns guest output (no host guides or menu).
Files are written under the configured user-data root's screenshots directory
(default saves/screenshots), with unique timestamp/suffix names and exclusive
creation. Guides are drawn over the host display, not the exact letterboxed
output rectangle. Screenshot dimensions/stride are validated, PNG CRC tables
are thread-safe, and Windows uses native wide paths. No SDK changes.

The Windows panel can open the screenshots directory. Opening Explorer may
end the current photo session on focus loss; an already-started screenshot
cannot be interrupted, but no further burst frames are scheduled after exit.

Photo grading now includes 21 presets (IDs 0–7 remain stable), optional
magenta/green tint, split toning and fade. Both renderer plugins support
color grading when their optional compute pipelines and storage image
formats are available; Vulkan graphics-gamma fallback remains ungraded.
Vulkan grades the same image before FXAA and recomputes FXAA luma. A new
SDK build is required. The existing grade test covers every preset,
zero-strength identity, bounds, tint, split tone, reset and wraparound.
The optional final tint argument preserves the previous console syntax.

Photo expression preview: choose a learned hero expression and hold duration
(200–6000 ms), then Play expression. Console: `photo expression 2 1500`.
Twelve upstream expression records are allowlisted. The existing one-shot
world-thread Lua lane publishes a generation-bound request, acknowledges
success separately, and runs normal simulation briefly before refreezing.
It never unlocks expressions or installs a persistent Lua script. A missing
acknowledgement cancels the session after one second; a queued cancelled
request is skipped. Screenshot scheduling is blocked during preview.
The normal world and NPCs advance while an expression plays; no simulation
rollback or exact animation-frame scrubbing is promised. Requires live game
validation of Lua availability, animation behavior and camera transitions.

Experimental photo environment: time in 30-minute menu steps (or decimal
hours via `photo time 17.5`), `photo time game` restores the game clock.
Eleven lighting/weather multipliers affect 14 upstream theme slots, with
`photo environment <channel 0..10> <factor 0..3>` using the menu order.
Weather controls scale existing effects, not spawn new weather. Reset,
exit, expiry or normal simulation restores owned words if the same loaded
world and object still exist and the values have not been replaced by the
engine. Time setter and theme rebuild require all three mapped guest
functions; missing functions are not called. These addresses and theme
layout come from upstream #169; real XEX/game testing is necessary. No
changes to save progression are intended, but game-side timing effects
cannot be validated in a standalone test. Do not use in an important save
until runtime restoration is verified.

Photo integration audit: menu environment adjustments snap to tenths, including
exact neutral 1.0; untouched neutral theme fields are skipped while owned fields
still restore. Camera dispatch requires mapped guest entrypoints and validates
world/memory identity after the first call. Optional cinema bars (1.85, 2.35,
2.39) are independent of composition guides and drawn only as host UI, not
baked into screenshots. The SDK-independent preview test checks these math
contracts; actual guest and overlay behavior still requires Windows testing.

Photo shortcut: opt in via [photo_mode] gamepad_toggle = "L3 + R3" (or
Guide, Off, or another pair of L3/R3/LB/RB). Guide requires the SDK
 guide_button cvar. The host pad is the SDK's merged user-0 stream, including
keyboard emulation; this is not physical-controller-only. Record shortcut in
the photo menu or use `photo shortcut record` with the menu open; release controls first and hold
the desired chord for 350 ms within 8 seconds. Runtime changes are not written
to TOML; see the shortcut sidecar notes below. Existing F8 opt-in is independent.
Brightness (0.4–2.5) adjusts midtones separately from exposure; optional last
argument to `photo grade ... [tint [brightness]]`. Old commands stay valid.

Photo settings now have Camera, Lens, Colour, Light, World and Capture pages;
LB/RB (default mapped Z/Tab) switch pages. D-pad selection wraps within the
current page. Capture includes controller-accessible Record/Disable shortcut
rows; B cancels recording. Shortcut preferences are automatically saved to
photo-shortcut.txt next to the executable, without rewriting TOML. This file
overrides [photo_mode] gamepad_toggle; delete it to return to the TOML value.
A failed save leaves the current run's selection active and reports failure.

Experimental P2.2 direct ranged aim: enable mouse_direct_look and
mouse_direct_aim under [input] in fable2_config.toml. Aim with the keyboard
binding for Y (RMB by default); the native cursor must report recently before
raw motion switches lanes. Mouse sensitivity defaults to 0.0007 cursor units
per pixel, with aspect-adjusted Y and optional inversion. Single-player only;
non-keyboard stick input remains native. Mouse highlight release is experimental. The
feature is off by default and bypassed in photo mode or with skipHash.

Mouse aim assist: `mouse_aim_magnet_speed = 0.35` enables slow-motion native
moving-pick nudges; zero disables them. `mouse_aim_assist = 1.0` preserves
native search weighting, with 0.5–8 available after actual mouse movement.
Both require experimental direct aim and mouse_aim_release. Fast sweeps
retain the 150 ms pick hold; nonzero native stick input takes priority.

Wheel target hopping: `mouse_aim_wheel = true` and `mouse_aim_hop_ms = 100`.
Requires direct aim and mouse release. Scroll up/right, down/left with an
existing highlight and idle native stick. At most three notches are queued;
stale scroll expires after one second, and loss of aim clears the queue.
The listener does not consume SDL wheel events. Native picking remains in charge.

P2.2 keyboard ownership: `mouse_aim_suppress_keyboard_sticks = true` removes
only keyboard-generated stick axes while ranged aiming is detected. The pinned
SDK captures the non-keyboard sticks in the same guest-user-0 poll, preserving
controller and remote-pad axes. Keyboard-bound Y is required for mouse aim;
meaningful non-keyboard activity takes priority. Rebuild both runtime SDKs
and the title after updating the submodule.

Developer console (`~`): `f2 aim status`, `f2 aim on`, `f2 aim off`,
`f2 aim set sens 0.001`, `f2 aim set sticky 0.2`, `f2 aim help`, and
`f2 aim reset` (restore startup TOML values). File transport uses the same
commands without the `f2` prefix. Session changes never save TOML; use the
launcher for persistent settings. Each edit drops pending aim input. Status
reports current route, highlight and lifetime counters (wheel attempts, not
confirmed switches). Direct camera and mouse look must already be enabled.

P2.2 integration validation: aim plans now have a route serial that changes on
reset, takeover or newer cursor calls. The cursor plan and config are captured
under one lock; stale decisions and target searches are rejected. Slow nudges
do not extend fast-sweep suppression. The SDK mouse-look activity query must be
exported by both rebuilt runtime DLLs. Runtime acceptance still requires a
real Windows build and a ranged-weapon save; see plans/ranged-aim-acceptance.md.
