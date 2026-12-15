#include "../../src/core/photo_input_math.h"
#include "../../src/core/photo_freeze_session.h"
#include <cassert>
#include <limits>
using namespace fable2::photomode;
static bool near(float a,float b) { return std::abs(a-b)<0.0001f; }
int main() {
  RawMotion m{};
  AccumulateRaw(m,10,-20);
  AccumulateRaw(m,0.25f,-0.5f);
  auto a=Move({}, {}, 0.001f,m);
  auto b=Move({}, {}, 0.1f,m);
  assert(near(a.yaw,b.yaw)&&near(a.pitch,b.pitch));
  assert(near(a.yaw,-10.25f*0.14323945f)&&near(a.pitch,20.5f*0.14323945f));
  AccumulateRaw(m,std::numeric_limits<float>::infinity(),0);
  assert(near(m.dx,10.25f));
  AccumulateRaw(m,5000,-5000);
  assert(m.dx==2000 && m.dy==-2000);
  Lens game{};
  assert(ValidLens(game));
  for (bool field : LensMask(game)) assert(!field);
  Lens off{60,DofMode::Off};
  auto mask=LensMask(off);
  for (size_t i=0;i<mask.size();++i)
    assert(mask[i]==(i==0||i==1||i==2||i==3||i==8||i==9));
  Lens focus{35,DofMode::Focus,0.1f,2,3,0.7f};
  assert(ValidLens(focus));
  auto dof=FocusValues(focus);
  assert(near(dof[0],0.7f)&&near(dof[1],0.7f));
  assert(dof[2]>=0.01f&&dof[2]<=dof[3]&&dof[3]<=dof[4]&&dof[4]<=dof[5]);
  focus.fov=151; assert(!ValidLens(focus));
  focus.fov=35; focus.strength=1.1f; assert(!ValidLens(focus));
  FreezeSession session;
  auto now=FreezeSession::Clock::now();
  assert(!session.SetLens(1,now,off));
  assert(session.Start(1,now,30,true));
  assert(session.SetLens(1,now,off));
  assert(session.Get(1,now).lens.fov==60);
  session.Stop();
  assert(session.Start(1,now,30));
  assert(session.Get(1,now).lens.fov==0);
}
