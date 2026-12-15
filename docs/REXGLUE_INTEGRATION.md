# P1.2 — ReXGlue selective integration

The Fable II fork uses MOTHblank/rexglue-sdk, not the original project's
SDK URL. At the start of this integration the pinned SDK
`b7bc6547efe1e14174d58ba2df0bbceda5036cd3` and the upstream game pin
`62d4f25796eac5a2494e5686a4ebe77171ca3c14` diverged from
`49b8314982c938ec73352c5826f6589414cc676f` (40 upstream-only commits,
37 fork-only commits). A wholesale repin would discard fork-specific work.

## Batch 1: shader correctness

Integrated into the custom SDK as `2e3fbc0a2a0e921a94468e1ece4474f228df0fb6`, via
[MOTHblank/rexglue-sdk#1](https://github.com/MOTHblank/rexglue-sdk/pull/1).

| Upstream SDK change | Effect | Integration |
| --- | --- | --- |
| [c04750fe2a](https://github.com/himdo/rexglue-sdk/commit/c04750fe2a0add5fef8d98eb4aba06a7683a2612) | Signed integer memexport rounding preserves source values | Ported |
| [0fe6654fde](https://github.com/himdo/rexglue-sdk/commit/0fe6654fdefe06e1130e8cf1e47a246577c804e3) | Bounds relative DXBC constant indices; upstream reports AMD device hangs | Ported, enabled by default |
| [e2a3c2920d](https://github.com/himdo/rexglue-sdk/commit/e2a3c2920d2e846da48d4175849a00304aaab8a3) | Vulkan samples texture-result exponent from the correct word | Ported |

All six source hunks applied with unique exact context. Source checks
verified both rounding sites, clamp bounds and exponent extraction.
This is not a native build or a GPU test.

## Batch 2: Vulkan correctness

Integrated as `6d60f62c535263afe8f15ea4c8528ea882e9cdba` via
[MOTHblank/rexglue-sdk#2](https://github.com/MOTHblank/rexglue-sdk/pull/2),
selectively adapting upstream SDK #57 (`62d4f25796`).

- Redundant predicated forward jumps in SPIR-V pixel shaders are omitted only
  when the intervening range has no incoming labels, predicate writes or
  ending/unconditional execs. Both the control-flow and instruction reads
  are bounded by the actual microcode storage. Vertex shaders and DXBC keep
  their original behavior.
- Capture and presentation ignore guest-output images that have never been
  successfully refreshed, avoiding undefined image contents and Debug-only
  assertion failures. Existing present gates and UI drawing are unchanged.
- Five selected patch hunks matched uniquely; ten post-commit source checks
  passed. The native SDK, generated SPIR-V and game have not been tested.

For local verification, check Vulkan glass, bottles and shiny surfaces
(e.g. Bowerstone Market), and check boot and capture before and after the
first successfully rendered guest frame. Repeat on Debug and Release.
Compare D3D12 as a control. Upstream Linux compiler flags and startup
diagnostics are deferred.

## Batch 3: narrower render-target extents (partial #150)

The existing custom SDK already contains the CPU vertex-shader draw extent
estimator, with `execute_unclipped_draw_vs_on_cpu` disabled by default.
[MOTHblank/rexglue-sdk#3](https://github.com/MOTHblank/rexglue-sdk/pull/3)
(`dee6a9d519393b806f86a0ef99d919526e854eb2`) adds full-range fallback for missing positions,
invalid perspective divisors, nonfinite projected coordinates and no usable
positions. It leaves the SDK default unchanged.

The game now exposes `[patches] faster_render_targets = false`. On opt-in,
the default Windows D3D12 plugin's estimator cvar is seeded after plugin
registration, before guest launch, only if the SDK cvar remains at its
default. Vulkan and explicit SDK overrides are unaffected.

**Depth-transfer elision is deferred.** Upstream SDK `80e0b5cf3d` uses a
raw vertex-position heuristic with a pitch margin to clear the entire depth
transfer list. The heuristic does not prove full coverage after vertex
transforms, scissor, or fragment rejection; moreover, the cache update
precedes pipeline setup, which can fail before the draw occurs. Do not
discard ownership transfers without proving overwrite coverage and handling
aborted draws. The extent estimator is independent of that heuristic.

Source checks passed; full native compilation and measured FPS gains have
not been verified. Compare identical scenes at 1x and 2x with the option
off/on, check depth/stencil and zone transitions for corruption, and use
`FABLE2_FPS_METER=1` for the rate and hitch metrics.

## Batch 4: experimental CPU terrain and skinning

[MOTHblank/rexglue-sdk#4](https://github.com/MOTHblank/rexglue-sdk/pull/4)
(`1e8dcf1ea5f1a8087b65757aa04fc3793c6d4023`) adapts upstream SDK bbd980029d and 22ef700ec1 to both
D3D12 and Vulkan. Known Fable II terrain and skinning vertex shaders can
compute the CPU-visible output without waiting for GPU readback. The GPU
draw and cache invalidation remain; mixed vertex/pixel exports and unknown
ranges are not substituted. The CPU paths check physical bounds and guest
heap access, index/constant bounds, export layout and texture sampling bounds.
Unsupported enabled candidates fall back to synchronous GPU readback; other
shaders keep the existing policy.

Both game and SDK switches remain off by default. Explicit SDK cvars take
precedence. Unlike upstream #149, this does not globally disable fast
memexport readback. CPU/GPU numerical parity, actual CPU freshness of input
ranges, memory synchronization and measured performance are not yet validated.
Check each switch independently with exact GPU readback as the reference;
inspect terrain edges, distant trees, animated characters, shadows and
zone transitions on both backends. Disable the experimental options on any
regression.

## Batch 5: GPU memory invalidation and optional persistent uploads

[MOTHblank/rexglue-sdk#5](https://github.com/MOTHblank/rexglue-sdk/pull/5)
(`67e8c37d18cbd63c13f3c3e6d94ff0b5212d94a8`) adapts upstream SDK `a56e5ae015`.
Committed physical allocations invalidate GPU copies even when the pages
were previously unwatched. The global critical region is acquired before the
heap mutex and retained through notification; the heap mutex is released
before calling listeners. Writable protection changes, including
write-combine, notify over the whole affected guest page range. Existing
watch cleanup is preserved. Reserve-only allocations do not notify.

The game exposes `[perf] refresh_gpu_memory_each_frame = true`.
Setting it false opts out of the SDK's per-frame CPU-upload refresh
(`clear_memory_page_state`), provided that SDK flag has no explicit
override. Unlike upstream #151, the refresh safety net stays on by default.
The SDK invalidation correction does not depend on this setting.

Catch2 regression coverage was added for physical commits, unaligned
writable protection and allocation variants. Source checks passed; native
tests, runtime contention and cache-coherency behavior are not yet verified.
Compare with the default refresh enabled, especially Bink intro/video
playback, dynamic buffers, zone changes and reallocated textures on both
backends. Restore the default if stale or missing geometry or video appears.
No measured performance gain is claimed.

## Batch 6: optional D3D12 frame-start synchronization

[MOTHblank/rexglue-sdk#6](https://github.com/MOTHblank/rexglue-sdk/pull/6)
(`0ea66b03d0f0b12d82b40f45bcd743f47eebf2f9`) adapts upstream SDK `e0c7207933`.
At guest frame opening, the D3D12 command processor can wait for the last
already-submitted fence. It merges this wait with the existing queue-limit
fence check, rejects an incomplete wait when enabled and never waits on the
open command list. Present pacing, frame limiters and Vulkan are unchanged.

The game exposes `[patches] gpu_frame_sync = false`. Enabling it seeds
`gpu_sync_at_frame_start` for the default Windows D3D12 plugin if no
explicit SDK override exists. Unlike upstream #158, it is opt-in pending
native validation. Compare flicker on distant trees, dog textures and
lighting with identical scenes at elevated internal resolutions. Measure
frame pacing and throughput; GPU-bound scenes may slow down. Source checks
passed; native build, fence failure behavior and gameplay remain untested.

## Batch 7: deferred morph release (upstream #188)

The game already names the dispatcher, release and Present orchestration
functions in its manifest. The new single-TU hooks defer only the release
with return address 0x8236C7E8, while the original dispatcher is active.
The pending call belongs to the same thread, context and guest base;
nested calls and missing Present have a bounded fallback. Restore the
entire post-call PPC context and host FP control state after draining.
No SDK changes or new manifest addresses are required.

Enable with `[patches] defer_morph_release = true` (requires
`realtime_texture_morphing = true`). Off by default pending guest
validation. The native scope test passed under Clang with ASan/UBSan.
This does not prove the original guest call's return value, stack argument
lifetime or lock ordering; verify generated code and zone transitions
on the supported GOTY payloads before enabling by default.

## Batch 8: shadow receiver stability (upstream #269)

Port the near/far directional shadow receiver correction from
`4e2d87eb6`. Recover the camera-forward axis from the other two axes and
correct only two UV coefficients in the staged upload. Reject nonfinite,
degenerate and unsupported projections; validate guest range access and
reject overlap with the cascade source. Use the existing runtime Memory
reference instead of upstream's GuestBase helper, which this fork lacks.
Two mid-asm hooks and the upload symbol follow upstream addresses.

Both `[patches] shadow_near_receiver_uv` and
`shadow_far_receiver_uv` default false. Native standalone math tests
passed with ASan/UBSan; generated guest code and in-game results are
unverified. Test both supported GOTY code profiles, near/far cascades,
camera movement, cutscenes and co-op on both backends. Distant filtering
artifacts are outside this patch. No SDK pin change.

## Remaining candidates

| Game PR / SDK commit | Prerequisite or reason to stage separately |
| --- | --- |
| #150 / 80e0b5cf3d | CPU extent option implemented; depth-transfer elision deferred until overwrite coverage and failed-draw handling are proven |
| #149 / bbd980029d, 22ef700ec1 | CPU terrain/skinning paths ported, opt-in; numerical parity and synchronization validation outstanding |
| #151 / a56e5ae015 | Physical invalidation ported; persistent uploads are opt-in pending runtime coherency validation |
| #158 / e0c7207933 | D3D12 frame-start synchronization ported, opt-in; native validation outstanding |
| #188 | Scoped deferred morph release ported, opt-in; guest ABI and rendering validation outstanding |
| #269 | Near/far receiver UV correction ported, opt-in; guest codegen and visual validation outstanding |
| #287 / 62d4f25796 | Vulkan shader and blank-frame fixes ported in batch 2; Linux compiler workarounds deferred |

## Local verification

Update the SDK submodule and rebuild the matched runtime and codegen using
`build.cmd`. Compare with the previous pin using identical settings and
game scenes. Inspect D3D12 skinning and trail effects, and Vulkan hero/dog
morph textures at several viewing distances. Confirm no device removal or
new shader validation errors. Do not interpret these ports as measured FPS
gains. If needed for comparison, use the previous pin; the DXBC relative
constant clamp has an upstream cvar `dxbc_clamp_relative_float_constants`.

No changes to the fork's input implementation, SDK URL or launcher packaging
are included in this batch.
