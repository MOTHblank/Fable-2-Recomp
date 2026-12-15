// Experimental photo-mode freeze: bounded, tied to a single loaded world.
#pragma once
#include <chrono>
#include <cstdint>
#include <mutex>
#include "photo_input_math.h"
#include "photo_lens.h"

namespace fable2::photomode {
class FreezeSession {
 public:
  using Clock = std::chrono::steady_clock;
  struct Request {
    uint64_t generation = 0;
    uint64_t epoch = 0;
    Clock::time_point deadline{};
    uint32_t world = 0;
    bool active = false;
    bool pose_enabled = false;
    Adjustment adjustment{};
    bool interactive = false;
    Lens lens{};
  };

  bool Start(uint64_t epoch, Clock::time_point now, int seconds, bool interactive = false) {
    if (!epoch || seconds < 1 || seconds > 30) return false;
    std::lock_guard<std::mutex> lock(mu_);
    request_ = {++generation_, epoch, now + std::chrono::seconds(seconds), 0, false, interactive, {}, interactive};
    return true;
  }

  bool SetPose(uint64_t epoch, Clock::time_point now, const Adjustment& a) {
    if (!Valid(a)) return false;
    std::lock_guard<std::mutex> lock(mu_);
    Expire(epoch, now);
    if (!request_.generation) return false;
    request_.pose_enabled = true;
    request_.adjustment = a;
    return true;
  }

  bool SetLens(uint64_t epoch, Clock::time_point now, const Lens& lens) {
    if (!ValidLens(lens)) return false;
    std::lock_guard<std::mutex> lock(mu_);
    Expire(epoch, now);
    if (!request_.generation) return false;
    request_.lens = lens;
    request_.pose_enabled = true;
    return true;
  }

  void Advance(uint64_t token, uint64_t epoch, Clock::time_point now, const Pad& pad, float dt,
               RawMotion mouse = {}) {
    std::lock_guard<std::mutex> lock(mu_);
    Expire(epoch, now);
    if (request_.generation == token && token && request_.active && request_.interactive)
      request_.adjustment = Move(request_.adjustment, pad, dt, mouse);
  }

  void StopInteractive() {
    std::lock_guard<std::mutex> lock(mu_);
    if (request_.interactive) request_ = {};
  }

  void Stop() {
    std::lock_guard<std::mutex> lock(mu_);
    request_ = {};
  }

  Request Get(uint64_t epoch, Clock::time_point now) {
    std::lock_guard<std::mutex> lock(mu_);
    Expire(epoch, now);
    return request_;
  }

  // A probe that belongs to a superseded request must not cancel or activate
  // the newer one. A change of world identity cancels rather than re-arms.
  bool Accept(uint64_t token, uint64_t epoch, Clock::time_point now, uint32_t world) {
    std::lock_guard<std::mutex> lock(mu_);
    Expire(epoch, now);
    if (!token || request_.generation != token) return false;
    if (!world || (request_.world && request_.world != world)) {
      request_ = {};
      return false;
    }
    request_.world = world;
    request_.active = true;
    return true;
  }

  void Cancel(uint64_t token) {
    std::lock_guard<std::mutex> lock(mu_);
    if (request_.generation == token) request_ = {};
  }

 private:
  void Expire(uint64_t epoch, Clock::time_point now) {
    if (request_.epoch != epoch || now >= request_.deadline) request_ = {};
  }

  std::mutex mu_;
  uint64_t generation_ = 0;
  Request request_{};
};

inline FreezeSession& Freeze() {
  static FreezeSession session;
  return session;
}
}  // namespace fable2::photomode
