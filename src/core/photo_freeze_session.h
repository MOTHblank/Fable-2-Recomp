// Experimental photo-mode freeze: bounded, tied to a single loaded world.
#pragma once
#include <chrono>
#include <cstdint>
#include <mutex>
#include "photo_input_math.h"
#include "photo_lens.h"
#include "photo_menu.h"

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
    Menu menu{};
    ShotPlan shots{};
    ExpressionPlan expression{};
    ShortcutAction shortcut_action=ShortcutAction::None;
  };

  bool Start(uint64_t epoch, Clock::time_point now, int seconds, bool interactive = false) {
    if (!epoch || seconds < 1 || seconds > 30) return false;
    std::lock_guard<std::mutex> lock(mu_);
    request_ = {++generation_, epoch, now + std::chrono::seconds(seconds), 0, false, interactive, {}, interactive};
    request_.menu.open = interactive;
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

  bool SetEnvironment(uint64_t token,uint64_t epoch,Clock::time_point now,const Environment& e) {
    if (!ValidEnvironment(e)) return false;
    std::lock_guard lock(mu_);
    if (!token || request_.generation!=token) return false;
    Expire(epoch,now);
    if (request_.generation!=token) return false;
    request_.menu.environment=e; return true;
  }
  bool SetGrade(uint64_t token, uint64_t epoch, Clock::time_point now, const Grade& grade) {
    if (!ValidGrade(grade)) return false;
    std::lock_guard lock(mu_);
    if (!token || request_.generation!=token) return false;
    Expire(epoch,now);
    if (request_.generation!=token) return false;
    request_.menu.grade=grade;
    return true;
  }
  bool QueueExpression(uint64_t token,uint64_t epoch,Clock::time_point now,unsigned index,int hold) {
    std::lock_guard lock(mu_);
    if (!token || request_.generation!=token) return false;
    Expire(epoch,now);
    if (!request_.active || !request_.interactive || request_.shots.Remaining()) return false;
    return request_.expression.Queue(index,hold,now,request_.deadline);
  }
  bool BindExpression(uint64_t token,uint64_t epoch,Clock::time_point now,uint64_t seq) {
    std::lock_guard lock(mu_);
    if (!token || request_.generation!=token) return false;
    Expire(epoch,now);
    return request_.active && request_.expression.Bind(seq,now,request_.deadline);
  }
  void RejectExpression(uint64_t token) {
    std::lock_guard lock(mu_);
    if (token && request_.generation==token &&
        request_.expression.phase==ExpressionPhase::Queued) request_.expression={};
  }
  bool CanRunExpression(uint64_t seq,uint64_t epoch,Clock::time_point now,uint32_t world) {
    std::lock_guard lock(mu_);
    Expire(epoch,now);
    return request_.active && request_.interactive && world && request_.world==world && request_.expression.CanRun(seq,now);
  }
  void TickExpression(uint64_t epoch,Clock::time_point now,uint64_t done,uint64_t success) {
    std::lock_guard lock(mu_);
    Expire(epoch,now);
    request_.expression.Tick(now,done,success);
    if (request_.expression.phase==ExpressionPhase::TimedOut) request_={};
  }
  bool StartShot(uint64_t token,uint64_t epoch,Clock::time_point now,ShotSettings settings) {
    std::lock_guard lock(mu_);
    if (!token || request_.generation!=token) return false;
    Expire(epoch,now);
    if (!request_.active || !request_.interactive || request_.expression.Busy()) return false;
    if (!request_.shots.Start(now,request_.deadline,settings)) return false;
    SetMenuOpen(request_.menu,false);
    request_.shortcut_action=ShortcutAction::None;
    return true;
  }
  bool CancelShot(uint64_t token,uint64_t epoch,Clock::time_point now) {
    std::lock_guard lock(mu_);
    if (!token || request_.generation!=token) return false;
    Expire(epoch,now);
    if (!request_.active) return false;
    request_.shots.Cancel(); return true;
  }
  uint64_t TakeShot(uint64_t token,uint64_t epoch,Clock::time_point now) {
    std::lock_guard lock(mu_);
    if (!token || request_.generation!=token) return 0;
    Expire(epoch,now);
    if (!request_.active || !request_.interactive || request_.expression.Busy()) return 0;
    return request_.shots.Take(now,request_.deadline);
  }
  bool FinishShot(uint64_t token,uint64_t serial,uint64_t epoch,Clock::time_point now,bool ok) {
    std::lock_guard lock(mu_);
    if (!token || request_.generation!=token) return false;
    Expire(epoch,now);
    return request_.active && request_.shots.Finish(serial,now,request_.deadline,ok);
  }
  bool MenuOpen(uint64_t token, uint64_t epoch, Clock::time_point now, bool open) {
    std::lock_guard lock(mu_);
    if (!token || request_.generation != token) return false;
    Expire(epoch,now);
    if (!token || request_.generation != token || !request_.interactive) return false;
    SetMenuOpen(request_.menu,open);
    if (!open) request_.shortcut_action=ShortcutAction::None;
    return true;
  }
  bool SetHud(uint64_t token, uint64_t epoch, Clock::time_point now, bool visible) {
    std::lock_guard lock(mu_);
    if (!token || request_.generation != token) return false;
    Expire(epoch,now);
    if (!token || request_.generation != token) return false;
    request_.menu.hide_hud = !visible;
    return true;
  }
  bool SetWorldIcons(uint64_t token, uint64_t epoch, Clock::time_point now, bool visible) {
    std::lock_guard lock(mu_);
    if (!token || request_.generation != token) return false;
    Expire(epoch,now);
    if (request_.generation != token) return false;
    request_.menu.hide_world_icons = !visible;
    return true;
  }
  bool MenuSelect(uint64_t token, uint64_t epoch, Clock::time_point now, Row row) {
    std::lock_guard lock(mu_);
    if (!token || request_.generation != token) return false;
    Expire(epoch,now);
    if (!token || request_.generation != token || !request_.active ||
        !request_.interactive || !request_.menu.open || static_cast<unsigned>(row)>=kRowCount) return false;
    request_.menu.selected=static_cast<unsigned>(row);
    return true;
  }
  ShortcutAction TakeShortcutAction(uint64_t token,uint64_t epoch,Clock::time_point now) {
    std::lock_guard lock(mu_);
    if (!token || request_.generation!=token) return ShortcutAction::None;
    Expire(epoch,now);
    if (!token || request_.generation!=token || !request_.active ||
        !request_.interactive || !request_.menu.open) return ShortcutAction::None;
    const auto action=request_.shortcut_action;
    request_.shortcut_action=ShortcutAction::None;
    return action;
  }
  bool MenuEdit(uint64_t token, uint64_t epoch, Clock::time_point now, Row row, int direction) {
    std::lock_guard lock(mu_);
    if (!token || request_.generation != token) return false;
    Expire(epoch,now);
    if (!token || request_.generation != token || !request_.active ||
        !request_.interactive || !request_.menu.open) return false;
    if (static_cast<unsigned>(row) >= kRowCount) return false;
    request_.menu.selected = static_cast<unsigned>(row);
    const auto action=EditRow(request_.menu,request_.adjustment,request_.lens,row,direction);
    return ApplyMenuAction(action,now);
  }
  void Advance(uint64_t token, uint64_t epoch, Clock::time_point now, const Pad& pad, float dt,
               RawMotion mouse = {}) {
    std::lock_guard<std::mutex> lock(mu_);
    if (!token || request_.generation != token) return;
    Expire(epoch, now);
    if (request_.generation != token || !token || !request_.active || !request_.interactive) return;
    const auto nav = Navigate(request_.menu,request_.adjustment,request_.lens,pad);
    if (!request_.menu.open) request_.shortcut_action=ShortcutAction::None;
    if (nav.exit) { request_ = {}; return; }
    if (nav.action!=MenuResult::None) { ApplyMenuAction(nav.action,now); return; }
    if (!nav.consume) request_.adjustment = Move(request_.adjustment,pad,dt,mouse);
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
    if (!token || request_.generation != token) return false;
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
  bool ApplyMenuAction(MenuResult action,Clock::time_point now) {
    if (action==MenuResult::Exit) { request_={}; return true; }
    if (action==MenuResult::RecordShortcut || action==MenuResult::DisableShortcut) {
      request_.shortcut_action=action==MenuResult::RecordShortcut?ShortcutAction::Record:ShortcutAction::Disable;
      return true;
    }
    if (action==MenuResult::CancelShot) { request_.shots.Cancel(); request_.shortcut_action=ShortcutAction::None; return true; }
    if (action==MenuResult::Expression) {
      return !request_.shots.Remaining() && request_.expression.Queue(request_.menu.expression,request_.menu.expression_hold_ms,now,request_.deadline);
    }
    if (action==MenuResult::Capture) {
      if (request_.expression.Busy()) return false;
      if (!request_.shots.Start(now,request_.deadline,request_.menu.shot)) return false;
      SetMenuOpen(request_.menu,false);
      request_.shortcut_action=ShortcutAction::None;
    }
    return true;
  }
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
