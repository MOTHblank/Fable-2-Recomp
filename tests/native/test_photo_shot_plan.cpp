#include "../../src/core/photo_shot_plan.h"
#include <cassert>
using namespace fable2::photomode;
using namespace std::chrono_literals;
int main() {
  ShotPlan p;
  const auto now=ShotPlan::Clock::now(), end=now+30s;
  assert(!p.Start(now,now+200ms,{}));
  assert(!p.Start(now,end,{0,6,750}));
  assert(p.Start(now,end,{2,3,500}));
  assert(!p.Start(now,end,{}));
  assert(!p.Take(now+2s,end));
  auto serial=p.Take(now+2250ms,end); assert(serial);
  assert(!p.Take(now+3s,end));
  assert(p.Finish(serial,now+4s,end,true));
  assert(p.Remaining()==2);
  assert(!p.Take(now+4499ms,end));
  assert(p.Take(now+4500ms,end)==serial);
  assert(p.Finish(serial,now+5s,end,false)&&!p.Remaining());
  assert(p.Start(now,end,{}));
  auto next=p.Take(now+250ms,end); assert(next&&next!=serial);
  assert(!p.Finish(serial,now+1s,end,true));
  p.Cancel();
  assert(!p.Finish(next,now+1s,end,true));
  assert(p.Start(now,end,{}));
  assert(!p.Take(end,end)&&!p.Remaining());
  assert(!p.Start(now,now+3s,{2,3,500}));
}
