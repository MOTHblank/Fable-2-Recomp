#include "../../src/core/photo_freeze_session.h"
#include <cassert>
using fable2::photomode::FreezeSession;
using namespace std::chrono;
int main() {
  FreezeSession s;
  const auto now = FreezeSession::Clock::time_point{} + seconds(100);
  assert(!s.Start(0, now, 10));
  assert(!s.Start(1, now, 0));
  assert(!s.Start(1, now, 31));
  assert(s.Start(1, now, 10));
  auto a = s.Get(1, now);
  assert(a.generation && !a.active);
  assert(s.Accept(a.generation, 1, now, 0x10000));
  assert(s.Get(1, now).active);
  assert(!s.Accept(a.generation, 1, now, 0x20000));
  assert(!s.Get(1, now).generation);
  assert(s.Start(1, now, 10));
  a = s.Get(1, now);
  assert(!s.Accept(a.generation, 2, now, 0x10000));
  assert(!s.Get(2, now).generation);
  assert(s.Start(2, now, 10));
  a = s.Get(2, now);
  assert(s.Get(2, now + seconds(9)).generation);
  assert(!s.Accept(a.generation, 2, now + seconds(10), 0x10000));
  assert(s.Start(2, now, 10));
  a = s.Get(2, now);
  assert(s.Start(2, now, 10));
  auto b = s.Get(2, now);
  s.Cancel(a.generation);
  assert(!s.Accept(a.generation, 2, now, 0x10000));
  assert(s.Accept(b.generation, 2, now, 0x10000));
  s.Stop();
  assert(!s.Get(2, now).generation);
  assert(s.Start(2, now, 10));
  b = s.Get(2, now);
  assert(!s.Accept(b.generation, 2, now, 0));
  assert(!s.Get(2, now).generation);
}
