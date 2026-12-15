#include "../../src/core/photo_shortcut.h"
#include <cassert>
using namespace fable2::photomode;
using namespace std::chrono_literals;
int main() {
  assert(ParseShortcut("Off")==0);
  assert(ParseShortcut("L3 + R3")==0xc0);
  assert(ParseShortcut("Guide")==0x400);
  assert(!ParseShortcut("L3") && !ParseShortcut("L3+L3"));
  assert(!ParseShortcut("Guide+RB") && !ParseShortcut("Start+Back"));
  assert(!ParseShortcut("LB+RB+") && !ParseShortcut(""));
  assert(ShortcutName(0xc0)=="L3 + R3");
  const auto now=ShortcutGate::Clock::now();
  ShortcutGate g; g.Configure(0xc0);
  assert(!g.Poll(true,true,0xc0,false,now));
  assert(!g.Poll(true,true,0,true,now));
  assert(!g.Poll(true,true,0x10c0,false,now));
  assert(g.Poll(true,true,0xc0,false,now));
  assert(!g.Poll(true,true,0xc0,false,now+1s));
  assert(!g.Poll(false,true,0,true,now+1s));
  assert(!g.Poll(true,true,0xc0,false,now+1s));
  g.Record(now);
  assert(!g.Poll(true,true,0x300,false,now));
  assert(!g.Poll(true,true,0,true,now));
  assert(!g.Poll(true,true,0x300,false,now+1s));
  assert(!g.Poll(true,true,0x300,false,now+1349ms));
  assert(g.Recording());
  assert(!g.Poll(true,true,0x300,false,now+1350ms));
  assert(!g.Recording() && g.Mask()==0x300 && g.RecordedCount()==1);
  assert(!g.Poll(true,true,0x300,false,now+2s));
  assert(!g.Poll(true,true,0,true,now+2s));
  assert(g.Poll(true,true,0x300,false,now+2s));
  g.Record(now); g.Poll(true,true,0,true,now+8s);
  assert(!g.Recording() && g.Mask()==0x300);
  g.Record(now); g.Poll(true,false,0,true,now);
  assert(!g.Recording() && g.RecordedCount()==1);
  g.Record(now); g.Poll(true,true,0,true,now);
  g.Poll(true,true,0x300,false,now+1s);
  g.Poll(true,true,0x300,false,now+1350ms);
  assert(!g.Recording() && g.Mask()==0x300 && g.RecordedCount()==2);
}
