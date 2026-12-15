#include "../../src/input/mouse_aim_route.h"
#include <cassert>
#include <limits>
using namespace fable2::mouseaim;
using namespace std::chrono_literals;
int main() {
  Route r;
  const auto t=Route::Clock::now();
  assert(!r.Poll(1,true,true,t));
  assert(!r.Feed(1,{5,5},t));
  assert(r.Cursor(1,10,t).x==0);
  assert(r.Poll(1,true,true,t+1ms));
  assert(r.Feed(1,{5,10},t+2ms));
  assert(r.Feed(1,{2,-1},t+3ms));
  auto p=r.Cursor(1,10,t+4ms);
  assert(p.x==7 && p.y==9);
  assert(r.Cursor(1,10,t+5ms).x==0);
  assert(r.Feed(1,{100,100},t+6ms));
  assert(r.Cursor(1,11,t+7ms).x==0);
  assert(!r.Poll(1,true,true,t+8ms));
  assert(!r.Poll(1,true,false,t+9ms));
  assert(!r.Poll(1,true,true,t+10ms));
  r.Cursor(1,11,t+11ms);
  assert(r.Poll(1,true,true,t+12ms));
  assert(r.Feed(2,{10,10},t+13ms)); // old lane drops motion
  assert(!r.Poll(2,true,true,t+14ms));
  assert(r.Cursor(2,11,t+15ms).x==0);
  assert(r.Poll(2,true,true,t+16ms));
  assert(r.Feed(2,{3,4},t+500ms)); // stale sample discarded
  assert(r.Cursor(2,11,t+501ms).x==0);
  assert(!r.Poll(2,true,true,t+502ms));
  assert(!r.Poll(2,false,true,t+503ms));
  p=CursorDelta({100,100},16.0/9.0,0.0007,1,false);
  assert(std::abs(p.x-0.07f)<1e-6f && std::abs(p.y-0.124444f)<1e-6f);
  p=CursorDelta({100,100},2,0.001,1,true);
  assert(std::abs(p.x-0.1f)<1e-6f && std::abs(p.y+0.2f)<1e-6f);
  p=CursorDelta({10000,-10000},2,0.01,4,false);
  assert(p.x==2 && p.y==-2);
  assert(CursorDelta({std::numeric_limits<float>::infinity(),0},2,0.001,1,false).x==0);
  p=CursorDelta({100,100},0,0,0,false);
  assert(std::abs(p.x-0.07f)<1e-6f && p.y>p.x);
}
