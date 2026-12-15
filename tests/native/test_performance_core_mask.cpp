#include "../../src/core/performance_core_mask.h"

#include <array>
#include <cassert>
#include <iostream>

int main() {
  using fable2::cpu_affinity::CpuClass;
  using fable2::cpu_affinity::PerformanceCoreMask;
  const std::array hybrid{CpuClass{0, 1}, CpuClass{1, 0},
                          CpuClass{2, 2}, CpuClass{3, 2}};
  assert(PerformanceCoreMask(hybrid, 0xF) == 0xC);
  assert(PerformanceCoreMask(hybrid, 0x7) == 0x4);
  assert(!PerformanceCoreMask(hybrid, 0x3));  // no highest-class cores allowed
  assert(!PerformanceCoreMask(hybrid, 0xC));  // already restricted
  assert(!PerformanceCoreMask(hybrid, 0));
  assert(!PerformanceCoreMask(hybrid, 0x1F));  // incomplete topology
  const std::array uniform{CpuClass{0, 0}, CpuClass{1, 0}};
  assert(!PerformanceCoreMask(uniform, 3));
  const std::array sparse{CpuClass{0, 0}, CpuClass{63, 1}};
  assert(PerformanceCoreMask(sparse, 0x8000000000000001ULL) ==
         0x8000000000000000ULL);
  const std::array invalid{CpuClass{0, 0}, CpuClass{64, 1}};
  assert(!PerformanceCoreMask(invalid, 1));
  const std::array duplicate{CpuClass{0, 0}, CpuClass{0, 1}};
  assert(!PerformanceCoreMask(duplicate, 1));
  assert(!PerformanceCoreMask({}, 1));
  std::cout << "Performance-core mask tests passed\n";
}
