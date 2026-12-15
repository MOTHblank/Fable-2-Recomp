#include "../../src/core/photo_input_math.h"
#include "../../src/core/photo_freeze_session.h"
#include <cassert>
#include <chrono>
using namespace fable2::photomode;
using namespace std::chrono;
static bool near(float a,float b) { return std::abs(a-b)<0.0001f; }
int main() {
  assert(Stick(6000)==0 && Stick(-6000)==0);
  assert(Stick(32767)==1 && Stick(-32768)==-1);
  assert(Trigger(30)==0 && Trigger(255)==1);
  Pad forward{}; forward.ly=32767;
  auto a=Move({},forward,0.1f);
  assert(near(a.forward,0.4f));
  assert(near(Move({},forward,20.0f).forward,0.4f));
  Pad diagonal=forward; diagonal.lx=32767;
  a=Move({},diagonal,0.1f);
  assert(near(std::hypot(a.right,a.forward),0.4f));
  Adjustment turned{}; turned.yaw=90;
  a=Move(turned,forward,0.1f);
  assert(near(a.right,-0.4f)&&near(a.forward,0));
  Pad look{}; look.rx=32767; look.ry=32767; look.rt=255;
  a=Move({},look,0.1f);
  assert(near(a.yaw,-9)&&near(a.pitch,7)&&near(a.up,0.4f));
  Adjustment manual{}; manual.pitch=120;
  assert(Move(manual,{},0.1f).pitch==120);
  a.pitch=89; a.up=100;
  a=Move(a,look,0.1f);
  assert(a.pitch==89 && a.up==100);
  InputGate gate;
  auto now=InputGate::Clock::time_point{}+seconds(1);
  Pad exit{}; exit.buttons=kExitButton;
  assert(gate.Route(1,true,exit,now).suppress);
  assert(!gate.Route(1,true,exit,now).exit);
  assert(Neutral(gate.Sample(1,now)));
  assert(gate.Route(1,true,{},now).suppress);
  assert(gate.Route(1,true,forward,now).suppress);
  assert(gate.Sample(1,now).ly==32767);
  assert(Neutral(gate.Sample(1,now+milliseconds(151))));
  assert(gate.Route(1,true,exit,now).exit);
  assert(gate.Route(0,true,exit,now).suppress);
  assert(!gate.Route(0,true,exit,now+milliseconds(500)).suppress);
  assert(gate.Route(2,true,{},now).suppress);
  assert(!gate.Route(2,false,forward,now).suppress);
  assert(Neutral(gate.Sample(2,now)));
  FreezeSession session;
  assert(session.Start(1,now,10,true));
  auto r=session.Get(1,now);
  assert(r.interactive && r.pose_enabled);
  assert(session.Accept(r.generation,1,now,0x10000));
  assert(session.MenuOpen(r.generation,1,now,false));
  session.Advance(r.generation,1,now,{},0.1f);
  session.Advance(r.generation,1,now,forward,0.1f);
  assert(near(session.Get(1,now).adjustment.forward,0.4f));
  session.StopInteractive();
  assert(!session.Get(1,now).generation);
  assert(session.Start(1,now,10));
  session.StopInteractive();
  assert(session.Get(1,now).generation);
}
