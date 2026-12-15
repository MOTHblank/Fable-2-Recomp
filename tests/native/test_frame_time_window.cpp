#include "../../src/diagnostics/frame_time_window.h"

#include <cassert>
#include <cmath>
#include <iostream>

int main() {
  using fable2::fpsmeter::FrameTimeWindow;
  auto near = [](double a, double b) { return std::abs(a - b) < 0.0001; };
  FrameTimeWindow meter;
  assert(!meter.Record(0));
  for (int i = 1; i < 100; ++i) assert(!meter.Record(i * 50'000));
  auto r = meter.Record(5'000'000);
  assert(r && near(r->rate, 20) && near(r->low1, 20));
  assert(near(r->worst_ms, 50) && r->hitches == 0 && r->total == 101);
  assert(!meter.Record(5'000'000));  // duplicate clock tick
  for (int i = 1; i < 100; ++i) assert(!meter.Record(5'000'000 + i * 50'000));
  r = meter.Record(10'000'000);
  assert(r && near(r->rate, 20) && r->total == 202);
  assert(near(r->elapsed_seconds, 10));

  FrameTimeWindow mixed;
  assert(!mixed.Record(0));
  int64_t now = 0;
  for (int i = 0; i < 198; ++i) {
    now += 20'000;
    assert(!mixed.Record(now));
  }
  now += 500'000;
  assert(!mixed.Record(now));
  r = mixed.Record(now + 540'000);
  assert(r && near(r->rate, 40) && near(r->low1, 2.0 / 1.04));
  assert(near(r->worst_ms, 540) && r->hitches == 2);

  FrameTimeWindow stall;
  assert(!stall.Record(1));
  r = stall.Record(3'000'000'001LL);  // greater than INT32_MAX microseconds
  assert(r && near(r->worst_ms, 3'000'000) && r->hitches == 1);
  assert(!stall.Record(0));  // clock reset must not create a negative sample
  assert(!stall.Record(1));
  std::cout << "Frame-time windows, 1% lows, hitches and clock edges passed\n";
}
