#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>

namespace fable2::cpu_affinity {

struct CpuClass {
  unsigned logical_index;
  unsigned efficiency_class;
};

// CPU sets describe one processor group. Higher efficiency class means
// higher performance. Never widen the process's existing affinity mask.
inline std::optional<uint64_t> PerformanceCoreMask(
    std::span<const CpuClass> cpus, uint64_t allowed) {
  if (cpus.empty() || !allowed) return std::nullopt;
  unsigned low = cpus.front().efficiency_class;
  unsigned high = low;
  uint64_t seen = 0;
  for (const auto& cpu : cpus) {
    if (cpu.logical_index >= 64) return std::nullopt;
    const uint64_t bit = uint64_t{1} << cpu.logical_index;
    if (seen & bit) return std::nullopt;
    seen |= bit;
    low = std::min(low, cpu.efficiency_class);
    high = std::max(high, cpu.efficiency_class);
  }
  // A partial topology cannot safely describe the process's allowed CPUs.
  if (low == high || (allowed & ~seen)) return std::nullopt;
  uint64_t mask = 0;
  for (const auto& cpu : cpus) {
    if (cpu.efficiency_class == high)
      mask |= uint64_t{1} << cpu.logical_index;
  }
  mask &= allowed;
  if (!mask || mask == allowed) return std::nullopt;
  return mask;
}

}  // namespace fable2::cpu_affinity
