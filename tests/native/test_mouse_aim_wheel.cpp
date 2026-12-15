#include "../../src/input/mouse_aim_wheel.h"
#include <cassert>
#include <limits>
using namespace fable2::mouseaim;
using namespace std::chrono_literals;
int main() {
  WheelQueue q;
  const auto t=WheelQueue::Clock::now();
  q.Feed(60,t);
  assert(q.Take(t,100)==0);
  q.Feed(60,t+1ms);
  assert(q.Take(t+1ms,100)==1);
  q.Feed(1200,t+2ms);
  assert(q.Take(t+100ms,100)==0);
  assert(q.Take(t+101ms,100)==1);
  assert(q.Take(t+201ms,100)==1);
  assert(q.Take(t+301ms,100)==1);
  assert(q.Take(t+401ms,100)==0);
  q.Feed(360,t+402ms);
  q.Feed(-60,t+403ms);
  assert(q.Take(t+403ms,0)==0);
  q.Feed(-60,t+404ms);
  assert(q.Take(t+404ms,0)==-1);
  q.Feed(60,t+405ms);
  q.Feed(60,t+1500ms);
  assert(q.Take(t+1500ms,0)==0);
  q.Feed(60,t+1501ms);
  assert(q.Take(t+1501ms,0)==1);
  q.Feed(std::numeric_limits<int32_t>::min(),t+1502ms);
  for(int i=0;i<3;++i) assert(q.Take(t+1502ms,0)==-1);
  assert(q.Take(t+1502ms,0)==0);
  q.Feed(120,t+1503ms);
  q.Clear();
  assert(q.Take(t+1503ms,0)==0);
  q.Feed(120,t+1504ms);
  assert(q.Take(t+1504ms,5000)==0);
  assert(q.Take(t+2502ms,5000)==1);
  q.Feed(120,t+2503ms);
  assert(q.Take(t+3503ms,0)==0);
}
