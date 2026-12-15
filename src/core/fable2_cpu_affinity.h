#pragma once

#include "performance_core_mask.h"

#include <rex/logging/macros.h>

#ifdef _WIN32
#include <windows.h>
#include <cstddef>
#include <cstring>
#include <vector>
#endif

namespace fable2 {

#ifdef _WIN32
inline void ApplyPerformanceCoreAffinity() {
  const HANDLE process = GetCurrentProcess();
  // A process affinity mask represents one processor group. Do not make
  // assumptions about group placement on systems spanning several groups.
  if (GetActiveProcessorGroupCount() != 1) {
    REXSYS_INFO("[perf] prefer_performance_cores: skipped on multi-group system");
    return;
  }

  DWORD_PTR process_mask = 0, system_mask = 0;
  if (!GetProcessAffinityMask(process, &process_mask, &system_mask) ||
      !process_mask) {
    REXSYS_WARN("[perf] prefer_performance_cores: could not read existing affinity");
    return;
  }

  ULONG length = 0;
  GetSystemCpuSetInformation(nullptr, 0, &length, process, 0);
  if (!length) return;
  std::vector<uint8_t> buffer(length);
  if (!GetSystemCpuSetInformation(
          reinterpret_cast<PSYSTEM_CPU_SET_INFORMATION>(buffer.data()),
          length, &length, process, 0) || length > buffer.size()) {
    REXSYS_WARN("[perf] prefer_performance_cores: CPU-set query failed");
    return;
  }

  std::vector<cpu_affinity::CpuClass> cpus;
  constexpr size_t header_size = offsetof(SYSTEM_CPU_SET_INFORMATION, CpuSet);
  for (size_t offset = 0; offset < length;) {
    const size_t remaining = length - offset;
    if (remaining < header_size) return;
    SYSTEM_CPU_SET_INFORMATION entry{};
    // Copy rather than dereference potentially unaligned variable-size records.
    std::memcpy(&entry, buffer.data() + offset,
                std::min(remaining, sizeof(entry)));
    if (entry.Size < header_size || entry.Size > remaining) return;
    if (entry.Type == CpuSetInformation) {
      if (entry.Size < sizeof(entry) || entry.CpuSet.Group != 0 ||
          entry.CpuSet.LogicalProcessorIndex >= sizeof(DWORD_PTR) * 8)
        return;
      cpus.push_back({entry.CpuSet.LogicalProcessorIndex,
                      entry.CpuSet.EfficiencyClass});
    }
    offset += entry.Size;
  }

  const auto mask = cpu_affinity::PerformanceCoreMask(cpus, process_mask);
  if (!mask) {
    REXSYS_INFO("[perf] prefer_performance_cores: no safe narrower mask");
    return;
  }
  if (!SetProcessAffinityMask(process, static_cast<DWORD_PTR>(*mask))) {
    REXSYS_WARN("[perf] prefer_performance_cores: affinity change failed ({})",
                GetLastError());
    return;
  }
  REXSYS_INFO("[perf] prefer_performance_cores: running on mask {:X}", *mask);
}
#else
inline void ApplyPerformanceCoreAffinity() {}
#endif

}  // namespace fable2
