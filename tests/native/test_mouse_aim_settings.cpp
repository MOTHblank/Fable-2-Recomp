#include "../../src/input/mouse_aim_settings.h"
#include <cassert>
using namespace fable2::mouseaim;
int main() {
  Settings s;
  assert(!s.mouse_direct_aim && s.mouse_aim_release);
  assert(SetSetting(s,"enabled","on") && s.mouse_direct_aim);
  assert(SetSetting(s,"sens","1e-3") && s.mouse_aim_sens==.001);
  assert(!SetSetting(s,"sens","nan") && s.mouse_aim_sens==.001);
  assert(!SetSetting(s,"sens","0.001junk") && s.mouse_aim_sens==.001);
  assert(!SetSetting(s,"sens","0,001") && s.mouse_aim_sens==.001);
  assert(!SetSetting(s,"yratio","0"));
  assert(SetSetting(s,"yratio","4") && s.mouse_aim_y_ratio==4);
  assert(SetSetting(s,"invert","true") && s.mouse_aim_invert_y);
  assert(SetSetting(s,"release","off") && !s.mouse_aim_release);
  assert(SetSetting(s,"sticky","0.5") && s.mouse_aim_stickiness==.5);
  assert(!SetSetting(s,"sticky","0.6") && s.mouse_aim_stickiness==.5);
  assert(SetSetting(s,"magnet","0") && s.mouse_aim_magnet_speed==0);
  assert(!SetSetting(s,"assist","inf") && s.mouse_aim_assist==1);
  assert(SetSetting(s,"assist","8") && s.mouse_aim_assist==8);
  assert(SetSetting(s,"wheel","false") && !s.mouse_aim_wheel);
  assert(SetSetting(s,"hopms","1000") && s.mouse_aim_hop_ms==1000);
  assert(!SetSetting(s,"hopms","100.5") && s.mouse_aim_hop_ms==1000);
  assert(!SetSetting(s,"hopms","9999999999999999999999"));
  assert(SetSetting(s,"suppress","0") && !s.mouse_aim_suppress_keyboard_sticks);
  assert(!SetSetting(s,"unknown","1"));
  assert(!SetSetting(s,"enabled","maybe") && s.mouse_direct_aim);
  assert(SetSetting(s,"enabled","off") && !s.mouse_direct_aim);
}
