#pragma once

#include <cstdint>
#include <optional>

namespace fable2::morph_release_defer {

// One pending call, confined to the owning dispatcher invocation and thread.
// Nested dispatchers do not defer or consume the outer invocation's request.
class Scope {
 public:
  struct Call {
    uint64_t r3, r4, lr;
  };

  Scope(const void* context, const void* base, bool enabled)
      : previous_(active_), context_(context), base_(base),
        enabled_(enabled && !previous_) {
    active_ = this;
  }
  ~Scope() { active_ = previous_; }
  Scope(const Scope&) = delete;
  Scope& operator=(const Scope&) = delete;

  static Scope* Find(const void* context, const void* base) {
    return active_ && active_->context_ == context && active_->base_ == base
               ? active_ : nullptr;
  }

  bool Defer(Call call) {
    if (!enabled_ || pending_) return false;
    pending_ = call;
    return true;
  }

  std::optional<Call> Take() {
    auto call = pending_;
    pending_.reset();
    return call;
  }

 private:
  inline static thread_local Scope* active_ = nullptr;
  Scope* previous_;
  const void* context_;
  const void* base_;
  bool enabled_;
  std::optional<Call> pending_;
};

}  // namespace fable2::morph_release_defer
