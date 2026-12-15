#include "../../src/core/photo_expression_plan.h"
#include "../../src/core/photo_freeze_session.h"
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
  FreezeSession s;
  assert(s.Start(1,now,30,true)); auto req=s.Get(1,now);
  assert(!s.QueueExpression(req.generation,1,now,2,1500));
  assert(s.Accept(req.generation,1,now,0x10000));
  assert(s.QueueExpression(req.generation,1,now,2,1500));
  assert(!s.StartShot(req.generation,1,now,{}));
  assert(s.BindExpression(req.generation,1,now,90));
  assert(s.CanRunExpression(90,1,now,0x10000));
  assert(!s.CanRunExpression(90,1,now,0x20000));
  s.TickExpression(1,now+100ms,90,90);
  assert(s.Get(1,now+100ms).expression.Thaw());
  s.TickExpression(1,now+1600ms,90,90);
  assert(!s.Get(1,now+1600ms).expression.Busy());
  assert(s.StartShot(req.generation,1,now+1600ms,{}));
  assert(!s.QueueExpression(req.generation,1,now+1600ms,2,1500));
  assert(s.CancelShot(req.generation,1,now+1600ms));
  assert(s.QueueExpression(req.generation,1,now+1600ms,2,1500));
  assert(s.BindExpression(req.generation,1,now+1600ms,91));
  s.TickExpression(1,now+2600ms,0,0);
  assert(!s.Get(1,now+2600ms).generation);
  assert(s.Start(2,now+3s,30,true));
  assert(!s.BindExpression(req.generation,1,now+3s,92));
  assert(s.Get(2,now+3s).generation);
}
