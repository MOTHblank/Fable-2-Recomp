# Fable II performance tuning

- D3D12 skips host compositor work for frames rejected by the existing presentation gates.
- A 60 FPS launcher preset uses `fast_guest_vblank_hz = 360`; unlimited stays at 1000. To revert, launch with `--fast_guest_vblank_hz 1000`.
- Guest thread yield batching defaults to 4. Restore `[perf] hotfunc_yield_every = 1` in `fable2_config.toml` if responsiveness or scheduling changes.

These changes do not alter image resolution or the existing shader correctness fixes. Frame-time gains are not benchmarked.

## Optional hybrid CPU scheduling

Set `prefer_performance_cores = true` under the existing `[perf]` section of
`fable2_config.toml` and restart. On Windows with a single processor group and
multiple CPU efficiency classes, this narrows the game's current process
mask to the highest-performance class. It never adds processors excluded by
an existing affinity mask. Uniform CPUs, multi-group systems, incomplete
CPU-set data and non-Windows builds are left unchanged. The default is false.

This is a config-file option, not a launcher setting. Restricting the entire
process can reduce throughput or increase contention, particularly on machines
with few performance cores. Compare identical gameplay scenes with
`FABLE2_FPS_METER=1` (including 1% lows and hitch counts); revert to false and
restart if it does not improve frame pacing. Actual gains on this fork have
not been measured.

See [the selective ReXGlue integration audit](REXGLUE_INTEGRATION.md) for SDK changes and validation status.

## Experimental narrower render-target extents

Set `faster_render_targets = true` in the existing `[patches]` section of
`fable2_config.toml` and restart using the default D3D12 plugin. This enables
CPU estimation of the height of unclipped draws to reduce unnecessary EDRAM
ownership transfers. Explicit SDK cvar overrides take precedence. The setting
does not delete depth/stencil transfers, and is off by default. Compare
identical scenes at 1x and 2x; disable it if rendering or pacing regresses.
The upstream combined optimization's reported FPS gain is not a benchmark
of this partial port.

## Experimental CPU terrain and skinning

Under the existing `[patches]` section, set `terrain_tess_cpu = true`
and/or `skinning_cpu = true`, then restart. These are independent opt-in
paths on D3D12 and Vulkan. They only substitute readback for known vertex
shaders, retaining GPU draws. Other shaders retain existing readback policy.
Both options default to false. Compare against synchronous GPU readback
(`readback_memexport_fast = false` in SDK configuration) when checking
visual or numerical correctness; no FPS gain has been measured on this fork.

## Experimental persistent GPU uploads

Set `refresh_gpu_memory_each_frame = false` in the existing `[perf]`
section and restart to rely on GPU memory write tracking instead of
refreshing CPU-uploaded pages every frame. The default is true. The SDK
physical allocation invalidation correction applies regardless of this
setting. Explicit SDK cvars take precedence. Test video playback and
dynamic geometry on both backends before using it permanently. Restore true
if textures, video or geometry become stale. Performance and coherency have
not been measured on this fork.

## Experimental GPU frame synchronization

Set `gpu_frame_sync = true` under the existing `[patches]` section and
restart with the default D3D12 plugin. This waits for prior submitted GPU
work at guest frame opening, targeting flicker from queued rendering.
Explicit SDK cvars take precedence. Default false; Vulkan is unchanged.
This is not a frame limiter and can reduce GPU-bound throughput. No
performance or visual improvement has been verified on this fork.
