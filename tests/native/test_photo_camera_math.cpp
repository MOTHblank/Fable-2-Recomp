#include "../../src/core/photo_camera_math.h"
#include "../../src/core/photo_freeze_session.h"
#include <cassert>
#include <limits>
using namespace fable2::photomode;
static bool near(float a,float b) { return std::abs(a-b)<1e-4f; }
int main() {
  const Pose start{{1,2,3},{0,0,0,1}};
  Pose p{};
  assert(AdjustPose(start,{2,4,6,0,0,0},p));
  assert(near(p.eye.x,3)&&near(p.eye.y,6)&&near(p.eye.z,9));
  assert(AdjustPose(start,{0,0,0,90,0,0},p));
  auto f = Rotate(p.rotation,{0,1,0});
  assert(near(f.x,-1)&&near(f.y,0)&&near(f.z,0));
  assert(AdjustPose(start,{0,0,0,0,90,0},p));
  f = Rotate(p.rotation,{0,1,0});
  assert(near(f.z,1));
  assert(AdjustPose(start,{0,0,0,0,0,90},p));
  f = Rotate(p.rotation,{0,1,0});
  assert(near(f.y,1));
  auto x = Rotate(p.rotation,{1,0,0});
  assert(near(x.z,-1));
  Pose rotated{{1,2,3},Axis(0,0,1,90)};
  assert(AdjustPose(rotated,{0,2,1,0,0,0},p));
  assert(near(p.eye.x,-1)&&near(p.eye.y,2)&&near(p.eye.z,4));
  assert(!AdjustPose(start,{101,0,0,0,0,0},p));
  assert(!AdjustPose(start,{0,0,0,0,181,0},p));
  assert(!AdjustPose(start,{std::numeric_limits<float>::quiet_NaN(),0,0,0,0,0},p));
  assert(!AdjustPose({{1,2,3},{0,0,0,0}}, {},p));
  assert(AdjustPose({{1,2,3},{0,0,0,2}}, {},p));
  assert(near(p.rotation.w,1));
  FreezeSession s;
  const auto now=FreezeSession::Clock::now();
  assert(!s.SetPose(1,now,{}));
  assert(s.Start(1,now,10));
  assert(s.SetPose(1,now,{1,2,3,4,5,6}));
  assert(s.Get(1,now).pose_enabled);
  assert(s.Get(1,now).adjustment.roll==6);
  assert(!s.SetPose(1,now,{0,0,0,0,181,0}));
  assert(s.Start(1,now,10));
  assert(!s.Get(1,now).pose_enabled);
  assert(!s.SetPose(2,now,{}));
}
