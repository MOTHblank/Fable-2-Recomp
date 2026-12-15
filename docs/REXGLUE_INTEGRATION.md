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

## Remaining candidates

| Game PR / SDK commit | Prerequisite or reason to stage separately |
| --- | --- |
| #150 / 80e0b5cf3d | Narrow render-target transfers; compare draw extent and depth/stencil coverage before seeding cvars |
| #149 / bbd980029d, 22ef700ec1 | CPU terrain/skinning; review backend-specific memexport/readback and buffer synchronization |
| #151 / a56e5ae015 | GPU memory invalidation when physical memory becomes writable; do not disable page refresh until callback correctness is verified |
| #158 / e0c7207933 | Frame-start synchronization; preserve the fork's frame limiter and present pacing |
| #188 | Deferred texture-morph release; verify Present and guest context ownership |
| #269 | Shadow receiver stability; verify both supported XEX profiles and existing hooks |
| #287 / 62d4f25796 | SPIR-V redundant predicated jumps and blank frame handling; separate from Linux compiler workarounds |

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
