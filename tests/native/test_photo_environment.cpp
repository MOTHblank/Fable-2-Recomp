#include "../../src/core/photo_environment_math.h"
#include "../../src/core/photo_freeze_session.h"
#include <cassert>
#include <limits>
using namespace fable2::photomode;
int main() {
  Environment e{};
  assert(ValidEnvironment(e));
  assert(StepTime(-1,1)==0 && StepTime(0,-1)==-1);
  assert(StepTime(-1,-1)==1410 && StepTime(1410,1)==-1);
  assert(StepTime(720,0)==720);
  e.minutes=1440; assert(!ValidEnvironment(e)); e.minutes=0;
  e.factors[0]=std::numeric_limits<float>::infinity(); assert(!ValidEnvironment(e));
  e.factors[0]=3; assert(ValidEnvironment(e));
  auto bits=[](float v){return std::bit_cast<uint32_t>(v);};
  OwnedWord w; uint32_t out=0;
  assert(w.Scale(bits(2),2,out)&&out==bits(4));
  assert(!w.Scale(bits(4),2,out));
  assert(w.Scale(bits(4),3,out)&&out==bits(6));
  assert(w.Scale(bits(6),1,out)&&out==bits(2)&&!w.owned);
  assert(w.Scale(bits(2),2,out));
  assert(!w.Restore(bits(5),out)&&!w.owned);
  assert(w.Scale(bits(5),2,out)&&out==bits(10));
  assert(w.Restore(bits(10),out)&&out==bits(5));
  assert(!w.Scale(bits(std::numeric_limits<float>::quiet_NaN()),2,out));
  assert(!w.Scale(bits(1),4,out));
  assert(ValidTime(0)&&ValidTime(1)&&!ValidTime(-1)&&!ValidTime(2));
  Menu menu; Adjustment a; Lens l;
  EditRow(menu,a,l,Row::TimeOfDay,1); assert(menu.environment.minutes==0);
  EditRow(menu,a,l,Row::Rain,-1); assert(menu.environment.factors[static_cast<unsigned>(EnvironmentChannel::Rain)]<1);
  EditRow(menu,a,l,Row::Reset,1); assert(menu.environment.minutes==-1);
  FreezeSession s; auto now=FreezeSession::Clock::now();
  assert(s.Start(1,now,30,true)); auto req=s.Get(1,now);
  assert(s.SetEnvironment(req.generation,1,now,e));
  assert(s.Get(1,now).menu.environment.minutes==0);
  assert(s.Start(2,now,30,true));
  assert(!s.SetEnvironment(req.generation,1,now,e));
  assert(s.Get(2,now).menu.environment.minutes==-1);
}
