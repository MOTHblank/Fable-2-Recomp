// Bounded expression preview; no guest or Lua dependency.
#pragma once
#include <array>
#include <chrono>
#include <cstdint>
namespace fable2::photomode {
struct Expression { const char* label; const char* record; };
inline constexpr std::array<Expression,12> kExpressions{{
  {"Heroic pose","ExpressionFlexLoop"}, {"Victory arm pump","ExpressionVictoryArmPump"},
  {"Dance","ExpressionDance"}, {"Laugh","ExpressionLaugh"},
  {"Sock puppet","ExpressionSockPuppet"}, {"Thumbs up","ExpressionThumbsUp"},
  {"Thumbs down","ExpressionThumbsDown"}, {"Whistle","ExpressionWhistle"},
  {"Growl","ExpressionGrowl"}, {"Scary laugh","ExpressionScaryLaugh"},
  {"Chicken","ExpressionChicken"}, {"Play dead","ExpressionPlayDead"}
}};
enum class ExpressionPhase { Idle, Queued, Awaiting, Playing, TimedOut };
struct ExpressionPlan {
  using Clock=std::chrono::steady_clock;
  ExpressionPhase phase=ExpressionPhase::Idle;
  unsigned index=0;
  int hold_ms=1500;
  uint64_t sequence=0;
  Clock::time_point until{};
  bool Busy() const { return phase!=ExpressionPhase::Idle; }
  bool Thaw() const { return phase==ExpressionPhase::Playing; }
  bool Queue(unsigned i,int hold,Clock::time_point now,Clock::time_point deadline) {
    if (Busy() || i>=kExpressions.size() || hold<200 || hold>6000 ||
        now+std::chrono::milliseconds(hold+2000)>=deadline) return false;
    index=i; hold_ms=hold; sequence=0; phase=ExpressionPhase::Queued;
    until=now+std::chrono::seconds(1); return true;
  }
  bool Bind(uint64_t seq,Clock::time_point now,Clock::time_point deadline) {
    if (phase!=ExpressionPhase::Queued || !seq || now>=until ||
        now+std::chrono::milliseconds(hold_ms+1000)>=deadline) return false;
    sequence=seq; phase=ExpressionPhase::Awaiting;
    until=now+std::chrono::seconds(1); return true;
  }
  bool CanRun(uint64_t seq,Clock::time_point now) const {
    return phase==ExpressionPhase::Awaiting && sequence==seq && now<until;
  }
  void Tick(Clock::time_point now,uint64_t done,uint64_t success) {
    if (phase==ExpressionPhase::Awaiting) {
      if (now>=until) { phase=ExpressionPhase::TimedOut; return; }
      if (done==sequence) {
        if (success!=sequence) { *this={}; return; }
        phase=ExpressionPhase::Playing; until=now+std::chrono::milliseconds(hold_ms);
      }
    } else if ((phase==ExpressionPhase::Queued || phase==ExpressionPhase::Playing) && now>=until) {
      *this={};
    }
  }
};
} // namespace fable2::photomode
