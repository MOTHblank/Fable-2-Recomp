#include "../../src/core/world_thread.h"

#include <cassert>
#include <thread>

int main() {
  using namespace fable2::worldthread;
  assert(!InService());
  {
    ServiceScope outer;
    assert(InService());
    {
      ServiceScope inner;
      assert(InService());
    }
    assert(InService());
    std::thread other([] {
      assert(!InService());
      ServiceScope scope;
      assert(InService());
      NotifyLoadComplete();
      assert(FirstRefusal("outside.lua"));
    });
    other.join();
    assert(InService());
    assert(LoadEpoch() == 1);
    assert(!FirstRefusal("outside.lua"));
  }
  assert(!InService());
  try {
    ServiceScope scope;
    throw 1;
  } catch (int) {
    assert(!InService());
  }
  assert(FirstRefusal("different.lua"));
  return 0;
}
