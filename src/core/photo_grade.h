// Synchronize the session grade at the render boundary; never change cvars.
#pragma once
#include "photo_freeze_session.h"
#include <rex/ui/color_grade.h>
namespace fable2::photomode {
inline std::mutex grade_mutex;
inline bool grade_enabled=false;
inline void ClearPhotoGrade() {
  std::lock_guard lock(grade_mutex);
  if (grade_enabled) { rex_set_swap_color_grade(nullptr); grade_enabled=false; }
}
inline void SyncPhotoGrade(uint64_t epoch, bool allowed) {
  std::lock_guard lock(grade_mutex);
  const auto req=Freeze().Get(epoch,FreezeSession::Clock::now());
  const auto m=BuildGrade(req.menu.grade);
  if (!allowed || !req.active || !m.enabled) {
    if (grade_enabled) { rex_set_swap_color_grade(nullptr); grade_enabled=false; }
    return;
  }
  rex::ui::SwapColorGrade grade;
  grade.enabled=1;
  grade.contrast=m.contrast; grade.gamma=m.gamma;
  float* rows[]={grade.row_r,grade.row_g,grade.row_b};
  for(unsigned i=0;i<3;++i) for(unsigned j=0;j<3;++j) rows[i][j]=m.rows[i][j];
  for (unsigned i=0;i<4;++i) {
    grade.shadows[i]=m.shadows[i]; grade.highlights[i]=m.highlights[i]; grade.fade[i]=m.fade[i];
  }
  rex_set_swap_color_grade(&grade); grade_enabled=true;
}
} // namespace fable2::photomode
