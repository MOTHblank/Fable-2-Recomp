#include "../../src/core/photo_shot_plan.h"
#include "../../src/core/photo_freeze_session.h"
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
  const auto second=p.Take(now+4500ms,end); assert(second&&second!=serial);
  assert(!p.Finish(serial,now+5s,end,true));
  assert(p.Finish(second,now+5s,end,false)&&!p.Remaining());
  assert(p.Start(now,end,{}));
  auto next=p.Take(now+250ms,end); assert(next&&next!=serial);
  assert(!p.Finish(serial,now+1s,end,true));
  p.Cancel();
  assert(!p.Finish(next,now+1s,end,true));
  assert(p.Start(now,end,{}));
  assert(!p.Take(end,end)&&!p.Remaining());
  assert(!p.Start(now,now+3s,{2,3,500}));
  FreezeSession session;
  assert(session.Start(1,now,30,true));
  const auto req=session.Get(1,now);
  assert(!session.StartShot(req.generation,1,now,{}));
  assert(session.Accept(req.generation,1,now,0x10000));
  assert(session.MenuEdit(req.generation,1,now,Row::Capture,1));
  assert(!session.Get(1,now).menu.open);
  assert(session.Get(1,now).shots.Remaining()==1);
  assert(session.MenuOpen(req.generation,1,now,true));
  assert(session.MenuEdit(req.generation,1,now,Row::Reset,1));
  assert(session.Get(1,now).shots.Remaining()==0);
  assert(session.StartShot(req.generation,1,now,{}));
  auto ticket=session.TakeShot(req.generation,1,now+250ms); assert(ticket);
  assert(session.Start(2,now+1s,30,true));
  assert(!session.FinishShot(req.generation,ticket,1,now+1s,true));
  assert(session.Get(2,now+1s).generation!=0);
}
