#include "../../src/input/mouse_aim_assist.h"
#include <cassert>
#include <limits>
using namespace fable2::mouseaim;
int main() {
  assert(AssistScale(0.1)==0.5 && AssistScale(9)==8);
  assert(AssistScale(0)==1 && AssistScale(-1)==1);
  const auto nan=std::numeric_limits<double>::quiet_NaN();
  assert(AssistScale(nan)==1);
  assert(SlowMove(.01,0,.05,.35));
  assert(!SlowMove(.1,0,.05,.35));
  assert(!SlowMove(.01,0,.05,0));
  assert(!SlowMove(.01,0,0,.35));
  assert(!SlowMove(.01,0,.4,.35));
  assert(!SlowMove(nan,0,.05,.35));
  float x=0,y=0;
  assert(NudgeStick(3,4,.01f,x,y));
  assert(std::abs(std::hypot(x,y)-.0105f)<1e-7f && x>0 && y>x);
  assert(NudgeStick(-1,0,.01f,x,y) && x<0 && y==0);
  assert(!NudgeStick(0,0,.01f,x,y));
  assert(!NudgeStick(1,0,0,x,y));
  assert(!NudgeStick(1,0,.25f,x,y));
  assert(PackStick(1,-1)==0x3f800000bf800000ull);
  assert(std::abs(NudgeOvershoot(.02,.03,1,0)-.02)<1e-9);
  assert(NudgeOvershoot(-.02,0,1,0)==0);
  assert(NudgeOvershoot(.06,0,1,0)==0);
  assert(NudgeOvershoot(nan,0,1,0)==0);
}
