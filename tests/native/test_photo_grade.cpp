#include "../../src/core/photo_grade_math.h"
#include "../../src/core/photo_freeze_session.h"
#include <cassert>
#include <limits>
#include <string_view>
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
  assert(kFilters.size()==21);
  assert(std::string_view(kFilters[3].name)=="Sepia");
  for(unsigned i=0;i<kFilters.size();++i) {
    Grade v{}; v.preset=i;
    const auto full=BuildGrade(v);
    assert(ValidGrade(v)&&full.enabled==(i!=0));
    for(auto row:full.rows) for(float cell:row) assert(std::isfinite(cell));
    v.strength=0;
    const auto zero=BuildGrade(v);
    assert(!zero.enabled && zero.rows==GradeMatrix{}.rows);
    assert(zero.shadows==GradeMatrix{}.shadows && zero.highlights==GradeMatrix{}.highlights);
    assert(zero.fade[3]==0);
  }
  Grade bright{}; bright.brightness=2;
  const auto lift=BuildGrade(bright);
  assert(lift.enabled && lift.gamma==0.5f && lift.rows==GradeMatrix{}.rows);
  bright.brightness=0.5f; assert(BuildGrade(bright).gamma==2);
  bright.brightness=0; assert(!ValidGrade(bright));
  Grade tinted{}; tinted.tint=.5f;
  auto t=BuildGrade(tinted);
  assert(t.enabled && t.rows[0][0]>1 && t.rows[1][1]<1 && t.rows[2][2]>1);
  tinted.tint=2; assert(!ValidGrade(tinted));
  Grade teal{}; teal.preset=10; teal.strength=.5f;
  auto split=BuildGrade(teal);
  assert(split.shadows[0]<0 && split.highlights[0]>0);
  Menu menu; Adjustment a; Lens l;
  EditRow(menu,a,l,Row::Filter,-1); assert(menu.grade.preset==20);
  EditRow(menu,a,l,Row::Filter,1); assert(menu.grade.preset==0);
  EditRow(menu,a,l,Row::Tint,1); assert(menu.grade.tint>0);
  EditRow(menu,a,l,Row::Brightness,1); assert(menu.grade.brightness>1);
  EditRow(menu,a,l,Row::Brightness,-1); assert(menu.grade.brightness==1);
  EditRow(menu,a,l,Row::Reset,1); assert(menu.grade.tint==0 && menu.grade.brightness==1);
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
