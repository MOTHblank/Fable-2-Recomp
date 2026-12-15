#include "../../src/core/photo_expression_plan.h"
#include <cassert>
using namespace fable2::photomode;
using namespace std::chrono_literals;
int main() {
  ExpressionPlan p;
  const auto now=ExpressionPlan::Clock::now(), end=now+30s;
  assert(!p.Queue(12,1500,now,end));
  assert(!p.Queue(0,199,now,end));
  assert(!p.Queue(0,6000,now,now+8s));
  assert(p.Queue(2,1500,now,end));
  assert(!p.Queue(3,1500,now,end));
  assert(!p.Bind(0,now,end));
  assert(p.Bind(42,now,end)&&p.CanRun(42,now)&&!p.CanRun(43,now));
  p.Tick(now+100ms,41,41); assert(!p.Thaw());
  p.Tick(now+200ms,42,0); assert(!p.Busy());
  assert(p.Queue(1,1500,now,end)&&p.Bind(43,now,end));
  p.Tick(now+100ms,43,43); assert(p.Thaw());
  p.Tick(now+1599ms,43,43); assert(p.Thaw());
  p.Tick(now+1600ms,43,43); assert(!p.Busy());
  assert(p.Queue(1,1500,now,end)&&p.Bind(44,now,end));
  p.Tick(now+1s,0,0); assert(p.phase==ExpressionPhase::TimedOut);
  assert(!p.CanRun(44,now+1s));
  p={}; assert(p.Queue(0,200,now,end));
  p.Tick(now+1s,0,0); assert(!p.Busy());
}
