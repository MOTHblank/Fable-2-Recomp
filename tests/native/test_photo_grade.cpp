#include "../../src/core/photo_grade_math.h"
#include "../../src/core/photo_freeze_session.h"
#include <cassert>
#include <limits>
using namespace fable2::photomode;
int main() {
  Grade g{};
  assert(ValidGrade(g)&&!BuildGrade(g).enabled);
  g.preset=1;
  const auto mono=BuildGrade(g);
  assert(mono.enabled&&mono.rows[0]==mono.rows[1]&&mono.rows[1]==mono.rows[2]);
  g.strength=0; assert(!BuildGrade(g).enabled);
  g.exposure=2; assert(BuildGrade(g).rows[0][0]==2);
  g.gamma=std::numeric_limits<float>::quiet_NaN(); assert(!ValidGrade(g)&&!BuildGrade(g).enabled);
  FreezeSession s; auto now=FreezeSession::Clock::now();
  assert(s.Start(1,now,30,true)); auto r=s.Get(1,now);
  assert(s.Accept(r.generation,1,now,0x10000));
  assert(s.MenuEdit(r.generation,1,now,Row::Filter,1));
  assert(s.Get(1,now).menu.grade.preset==1);
  assert(s.MenuEdit(r.generation,1,now,Row::Reset,1));
  assert(!BuildGrade(s.Get(1,now).menu.grade).enabled);
  assert(s.Start(2,now,30,true));
  assert(!s.Accept(r.generation,1,now,0x10000));
  assert(s.Get(2,now).generation!=0);
}
