// fps_meter.h - lightweight per-frame rate meter for verifying FPS changes.
//
// Strong override of the recompiled main-loop function MainRenderLoop_82B9CD68
// (0x82B9CD68; renamed from sub_82B9CD68 in fable_2_manifest.toml). One
// call per frame; ~33 ms period at the 30 fps cap, see
// docs/FPS_CAP_INVESTIGATION.md). Counts invocations over 5 s windows and
// appends one line per completed window to fps_meter.log (CWD = exe dir).
// Includes wall-clock time, elapsed seconds, main-loop FPS, 1% low (inverse
// mean of the slowest 1% of intervals), worst interval and hitches > 50 ms.
// These are main-loop intervals, not GPU/presentation measurements.
// Forward-only: the override just counts, then calls the original
// __imp__ entry point, so it is safe to leave compiled in.
//
// Enabled with the FABLE2_FPS_METER=1 environment variable. Off by default.
// Include this header in the app's main TU (main.cpp) - the strong override
// below then binds in place of the weak recompiled symbol.

#pragma once

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <mutex>

#include "frame_time_window.h"

#include <rex/ppc/func.h>

#include "fable2_func_trace.h"
#include "fable2_f5_lua.h"  // F5 external-Lua run (polled per frame)

namespace fable2::functrace_window {

// Traces a bounded time window of the (unfiltered) guest call stream, armed
// from the main loop so it lines up with a known on-screen moment (e.g. the
// main menu) without running a multi-GB unfiltered trace for the whole boot.
//
//   FABLE2_TRACE_WINDOW=1         arm the window
//   FABLE2_TRACE_DELAY=<sec>      start this many seconds after the first
//                                 main-loop call (default 0)
//   FABLE2_TRACE_DUR=<sec>        trace duration in seconds (default 5)
//   FABLE2_TRACE_FILTER=<substr>  optional name filter while the window is
//                                 open (default: everything)
//
// Writes the usual fable2_func_trace.log (append) + summary files.
inline bool enabled() {
#ifdef _WIN32
  char v[8] = {};
  size_t n = 0;
  return ::getenv_s(&n, v, sizeof(v), "FABLE2_TRACE_WINDOW") == 0 && v[0] == '1';
#else
  const char* v = std::getenv("FABLE2_TRACE_WINDOW");
  return v != nullptr && v[0] == '1';
#endif
}

inline double delay_seconds() {
  const char* v = std::getenv("FABLE2_TRACE_DELAY");
  return v ? std::atof(v) : 0.0;
}

inline double duration_seconds() {
  const char* v = std::getenv("FABLE2_TRACE_DUR");
  return v ? std::atof(v) : 5.0;
}

inline void run_window(int64_t now_us) {
  if (!enabled()) return;
  static const int64_t t0 = now_us;  // first main-loop call
  const double delay_s = delay_seconds();
  const double dur_s = duration_seconds();
  const int64_t start_us = t0 + static_cast<int64_t>(delay_s * 1e6);
  const int64_t end_us = start_us + static_cast<int64_t>(dur_s * 1e6);
  if (now_us < start_us) return;
  if (now_us < end_us) {
    if (!fable2::functrace::enabled()) {
      const char* f = std::getenv("FABLE2_TRACE_FILTER");
      if (f) Fable2FuncTraceSetFilter(f);
      fable2::functrace::set_enabled(true);
      std::fprintf(stderr,
                   "[functrace-window] tracing %.1fs starting now\n", dur_s);
    }
  } else {
    if (fable2::functrace::enabled()) {
      fable2::functrace::set_enabled(false);
      fable2::functrace::flush();
      std::fprintf(stderr, "[functrace-window] window done, log flushed\n");
    }
  }
}

}  // namespace fable2::functrace_window

namespace fable2::fpsmeter {

inline bool enabled() {
  static const bool e = [] {
    const char* v = std::getenv("FABLE2_FPS_METER");
    return v && v[0] == '1';
  }();
  return e;
}

}  // namespace fable2::fpsmeter

// Per-frame hook for the main-menu mod item (fable2_modmenu.h, included
// after this header). Kept as a forward declaration here so the mod menu can
// keep its label cache fresh every frame without redefining the render-loop
// override (which this header owns). Defined in fable2::modmenu::on_frame.
namespace fable2 { namespace modmenu { void on_frame(uint8_t* base); } }

extern "C" void MainRenderLoop_82B9CD68(PPCContext& ctx, uint8_t* base) {
  // Bounded unfiltered trace window (FABLE2_TRACE_WINDOW=1); see above.
  fable2::functrace_window::run_window(
      std::chrono::duration_cast<std::chrono::microseconds>(
          std::chrono::steady_clock::now().time_since_epoch())
          .count());
  if (fable2::fpsmeter::enabled()) {
    static std::mutex mutex;
    std::lock_guard<std::mutex> lock(mutex);
    static fable2::fpsmeter::FrameTimeWindow meter;
    static std::ofstream logf("fps_meter.log", std::ios::out | std::ios::trunc);
    const auto now_us = std::chrono::duration_cast<std::chrono::microseconds>(
                            std::chrono::steady_clock::now().time_since_epoch()).count();
    if (const auto report = meter.Record(now_us); report && logf) {
      char clock[16] = "";
      const std::time_t tt = std::time(nullptr);
      std::tm tmv{};
#ifdef _WIN32
      if (localtime_s(&tmv, &tt) == 0)
#else
      if (localtime_r(&tt, &tmv))
#endif
        std::strftime(clock, sizeof(clock), "%H:%M:%S", &tmv);
      char buf[256];
      std::snprintf(buf, sizeof(buf),
                    "%s t=%.0fs mainloop rate=%.1f/s low1%%=%.1f worst=%.1fms hitches>50ms=%llu (total %llu)\n",
                    clock, report->elapsed_seconds, report->rate, report->low1, report->worst_ms,
                    static_cast<unsigned long long>(report->hitches),
                    static_cast<unsigned long long>(report->total));
      logf << buf;
      logf.flush();
    }
  }
  // F5 (host) -> latch a request for the next world update.
  fable2::mnkconfig::SyncLiveSettings();
  fable2::f5lua::poll_f5();
  // The world-update hook services F5 and game Lua, not this render hook.
  fable2::console::poll(ctx, base);
  // Main-menu mod item: keep the relabeled row's string cache fresh.
  fable2::modmenu::on_frame(base);
  fable2::photomode::SyncPhotoGrade(fable2::worldthread::LoadEpoch(),fable2::photomode::photo_focused.load());
  const fable2::photomode::ScopedHud photo_hud;
  const fable2::photomode::ScopedWorldIcons photo_world_icons;
  __imp__MainRenderLoop_82B9CD68(ctx, base);
}
