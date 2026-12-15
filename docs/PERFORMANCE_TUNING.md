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
