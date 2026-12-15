// Host RunScript may run only at the world-update boundary (upstream #184/#195).
#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_set>

namespace fable2::worldthread {
inline thread_local unsigned service_depth = 0;
struct ServiceScope {
  ServiceScope() { ++service_depth; }
  ~ServiceScope() { --service_depth; }
  ServiceScope(const ServiceScope&) = delete;
  ServiceScope& operator=(const ServiceScope&) = delete;
};
inline bool InService() { return service_depth != 0; }

inline bool FirstRefusal(const std::string& path) {
  static std::mutex mutex;
  static std::unordered_set<std::string> refused;
  std::lock_guard<std::mutex> lock(mutex);
  return refused.insert(path).second;
}

// The Gameface callback can run on a different thread from the world.
inline std::atomic<uint64_t> load_epoch{0};
inline void NotifyLoadComplete() { load_epoch.fetch_add(1, std::memory_order_release); }
inline uint64_t LoadEpoch() { return load_epoch.load(std::memory_order_acquire); }
}  // namespace fable2::worldthread
