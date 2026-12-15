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
