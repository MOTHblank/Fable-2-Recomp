#include "../../src/core/photo_menu.h"
#include "../../src/core/photo_freeze_session.h"
#include <cassert>
using namespace fable2::photomode;
int main() {
  Menu m{}; m.open=true;
  Adjustment a{}; Lens l{};
  Pad p{}; p.buttons=0x0008;
  assert(Navigate(m,a,l,p).consume && l.fov==60);
  Navigate(m,a,l,p); assert(l.fov==60);
  Navigate(m,a,l,{}); Navigate(m,a,l,p); assert(l.fov==65);
  Navigate(m,a,l,{}); p.buttons=0x0001; Navigate(m,a,l,p);
  assert(m.selected==kRowCount-1);
  Navigate(m,a,l,{}); p.buttons=0x0008; assert(!Navigate(m,a,l,p).exit);
  Navigate(m,a,l,{}); p.buttons=0x1000; assert(Navigate(m,a,l,p).exit);
  Navigate(m,a,l,{}); p.buttons=0x0020; assert(Navigate(m,a,l,p).consume && !m.open);
  p.buttons=0; p.ly=32767; assert(Navigate(m,a,l,p).consume);
  assert(Navigate(m,a,l,{}).consume);
  assert(!Navigate(m,a,l,p).consume);
  EditRow(m,a,l,Row::Hud,1); assert(m.hide_hud);
  EditRow(m,a,l,Row::WorldIcons,1); assert(m.hide_world_icons);
  EditRow(m,a,l,Row::Cinema,1); assert(m.cinema==CinemaBars::Ratio185);
  EditRow(m,a,l,Row::Guide,1); assert(m.guide==Guide::Thirds && m.cinema==CinemaBars::Ratio185);
  EditRow(m,a,l,Row::Reset,1); assert(!m.hide_hud && !m.hide_world_icons && l.fov==0);
  assert(m.cinema==CinemaBars::Off && m.guide==Guide::Off);
  FreezeSession s;
  auto now=FreezeSession::Clock::now();
  assert(s.Start(1,now,30,true));
  auto req=s.Get(1,now); assert(req.menu.open);
  assert(s.Accept(req.generation,1,now,0x10000));
  assert(s.MenuEdit(req.generation,1,now,Row::Fov,1));
  assert(s.Get(1,now).lens.fov==60);
  s.Advance(req.generation,1,now,p,0.1f); assert(s.Get(1,now).adjustment.forward==0);
  assert(s.MenuOpen(req.generation,1,now,false));
  s.Advance(req.generation,1,now,p,0.1f); assert(s.Get(1,now).adjustment.forward==0);
  s.Advance(req.generation,1,now,{},0.1f);
  s.Advance(req.generation,1,now,p,0.1f); assert(s.Get(1,now).adjustment.forward>0);
  assert(s.Start(1,now,30,true));
  assert(!s.MenuEdit(req.generation,1,now,Row::Exit,1));
  assert(!s.SetHud(req.generation,1,now,false));
  assert(!s.SetWorldIcons(req.generation,1,now,false));
  const auto next=s.Get(1,now);
  assert(s.SetWorldIcons(next.generation,1,now,false));
  assert(s.Get(1,now).menu.hide_world_icons);
}
