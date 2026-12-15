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
  HighlightPull pull;
  assert(!pull.Step(1,2,{.06f,0},.1,true,true,t).release);
  auto d=pull.Step(1,2,{.06f,0},.1,true,true,t+10ms);
  assert(d.release && d.suppress && std::abs(d.delta.x-.02f)<1e-6f);
  d=pull.Step(0,0,{},.1,true,true,t+20ms);
  assert(d.suppress && !d.release);
  assert(!pull.Step(0,0,{},.1,true,true,t+160ms).suppress);
  assert(!pull.Step(1,2,{.06f,0},.1,true,true,t+170ms).release);
  assert(!pull.Step(1,3,{.06f,0},.1,true,true,t+180ms).release);
  assert(!pull.Step(1,3,{.06f,0},.1,true,true,t+400ms).release);
  assert(!pull.Step(1,3,{.06f,0},.1,true,false,t+410ms).release);
  assert(!pull.Step(1,3,{.06f,0},.1,true,true,t+420ms).release);
  assert(!pull.Step(1,3,{1,0},.1,false,true,t+430ms).release);
  assert(!pull.Step(1,0,{1,0},0,true,true,t+440ms).release);
  d=pull.Step(1,3,{.03f,0},0,true,true,t+450ms);
  assert(d.release && std::abs(d.delta.x-.03f)<1e-6f);
  d=pull.Step(0,0,{.2f,0},.1,false,true,t+460ms);
  assert(!d.suppress && d.delta.x==.2f);
  { SearchScope outer(10); assert(suppressed_search_owner==10);
    { SearchScope inner(20); assert(suppressed_search_owner==20); }
    assert(suppressed_search_owner==10); }
  assert(suppressed_search_owner==0);
  HighlightPull magnet;
  d=magnet.Step(0,0,{},.1,true,true,t, .35,2);
  assert(!d.magnet && d.scale==1);
  d=magnet.Step(0,0,{.01f,0},.1,true,true,t+50ms,.35,2);
  assert(d.magnet && d.suppress && d.scale==2);
  d=magnet.Step(0,0,{.1f,0},.1,true,true,t+100ms,.35,2);
  assert(!d.magnet && d.suppress);
  d=magnet.Step(0,0,{},.1,true,true,t+260ms,.35,2);
  assert(!d.magnet && !d.suppress && d.scale==2);
  d=magnet.Step(0,0,{},.1,true,false,t+270ms,.35,2);
  assert(!d.magnet && d.scale==1);
  { SearchScope outer(10,false,2); assert(scaled_search_owner==10 && search_scale==2);
    { SearchScope inner(20,true); assert(suppressed_search_owner==20 && scaled_search_owner==0); }
    assert(scaled_search_owner==10 && search_scale==2); }
  assert(scaled_search_owner==0 && search_scale==1);
  Route wheel;
  wheel.Poll(1,true,true,t); wheel.Cursor(1,10,t);
  assert(wheel.Poll(1,true,true,t+1ms));
  wheel.FeedWheel(1,120,t+2ms); // no observed highlight yet
  assert(wheel.Hop(1,10,true,true,100,t+3ms)==0);
  wheel.FeedWheel(1,360,t+4ms);
  assert(wheel.Hop(1,10,true,true,100,t+5ms)==1);
  assert(wheel.Hop(1,10,true,true,100,t+6ms)==0);
  assert(wheel.Hop(1,10,false,true,100,t+7ms)==0);
  assert(wheel.Hop(1,10,true,true,100,t+105ms)==0);
  wheel.FeedWheel(1,-120,t+106ms);
  assert(wheel.Hop(1,10,true,true,100,t+107ms)==-1);
  wheel.FeedWheel(1,120,t+108ms);
  wheel.Cursor(1,11,t+109ms);
  assert(wheel.Hop(1,10,true,true,0,t+110ms)==0);
  Route ownership;
  // A physical Y press can establish detection but never owns the mouse.
  assert(!ownership.Poll(1,true,true,t,false));
  ownership.Cursor(1,42,t+1ms);
  assert(!ownership.Poll(1,true,true,t+2ms,false));
  assert(ownership.Detected(t+2ms));
  assert(!ownership.Feed(1,{10,10},t+3ms));
  // Keyboard takes ownership when the other device is neutral.
  assert(ownership.Poll(1,true,true,t+4ms,true));
  assert(ownership.Feed(1,{2,3},t+5ms));
  // Controller takeover discards pending motion immediately.
  assert(!ownership.Poll(1,true,true,t+6ms,false));
  assert(ownership.Detected(t+6ms));
  assert(ownership.Cursor(1,42,t+7ms).x==0);
  assert(ownership.Poll(1,true,true,t+8ms,true));
  assert(ownership.Cursor(1,42,t+9ms).x==0);
  assert(!ownership.Poll(1,true,false,t+10ms,true));
  assert(!ownership.Detected(t+10ms));
  Route guarded;
  guarded.Poll(1,true,true,t); guarded.Cursor(1,42,t);
  guarded.Poll(1,true,true,t+1ms); guarded.Cursor(1,42,t+2ms);
  auto stamp=guarded.Stamp();
  assert(guarded.Valid(stamp,t+2ms));
  guarded.Poll(1,true,true,t+3ms,false);
  assert(!guarded.Valid(stamp,t+3ms));
  guarded.Poll(1,true,true,t+4ms,true);
  guarded.Cursor(1,42,t+5ms);
  assert(!guarded.Valid(stamp,t+5ms));
  stamp=guarded.Stamp();
  guarded.Cursor(1,42,t+6ms);
  assert(!guarded.Valid(stamp,t+6ms));
  stamp=guarded.Stamp();
  guarded.Reset();
  guarded.Poll(1,true,true,t+7ms); guarded.Cursor(1,42,t+7ms);
  guarded.Poll(1,true,true,t+8ms);
  assert(!guarded.Valid(stamp,t+8ms));
  stamp=guarded.Stamp();
  assert(guarded.Valid(stamp,t+8ms));
  guarded.Cursor(1,43,t+9ms);
  assert(!guarded.Valid(stamp,t+9ms));
  { SearchScope a(42,true,1,stamp);
    assert(search_stamp.serial==stamp.serial);
    { SearchScope b(43,false,2,{}); assert(search_stamp.owner==0); }
    assert(search_stamp.owner==42); }
  assert(search_stamp.owner==0);
  HighlightPull slow;
  slow.Step(0,0,{},.1,true,true,t,.35,1);
  d=slow.Step(0,0,{.01f,0},.1,true,true,t+50ms,.35,1);
  assert(d.magnet && d.suppress);
  d=slow.Step(0,0,{},.1,true,true,t+60ms,.35,1);
  assert(!d.magnet && !d.suppress);
}
