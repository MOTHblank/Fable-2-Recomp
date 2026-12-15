# P2.2 runtime acceptance (pending)
Run on a supported Windows game profile with matched source-built D3D12 and Vulkan runtime packages. Use a save with a ranged weapon and multiple targetable actors. Do not enable direct aim by default until these checks pass.

| Scenario | Expected result |
| --- | --- |
| Stock config, Direct aim off | Original aim, movement, prompts and camera unchanged |
| Direct camera + mouse look + opt-in | RMB/Y binding aims; reticle follows mouse; release returns camera without replay |
| Aim and WASD, then release Y | Keyboard sticks suppressed only during detected aim; movement returns |
| Physical pad Y, sticks and simultaneous mouse | Controller owns native aiming; physical axes preserved |
| Fast sweep and slow sweep | Fast hold expires; slow nudge picks nearby targets without persistent drift |
| Highlight pull, below/above threshold | Holds below threshold; release uses native handle reset; no jump |
| Wheel up/down, rapid reversal, idle | Native directional hops; queue bounded; no delayed hops after aim ends |
| Photo mode, focus loss, cursor unlock, loading | No aim writes or stale movement; settings retained |
| Console setting changes during aim | New settings applied after re-detection; no replay |
| 16:9, 21:9 and resize | Consistent vertical sensitivity |
| Both renderers, Debug/Release | No unresolved exports; no guest faults; original cursor call forwarded |
| Multiple targeting objects | Fail closed; co-op remains unsupported |

Record `f2 aim status` before/after each scenario and capture game log plus exact build profile and SDK pin. The counters show attempted hops, not confirmed switches. Report observed failures separately from source-only verification.
