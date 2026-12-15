#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

namespace fable2::fpsmeter {

struct WindowReport {
  double elapsed_seconds = 0;
  double rate = 0;
  double low1 = 0;
  double worst_ms = 0;
  uint64_t hitches = 0;
  uint64_t total = 0;
};

// Record main-loop timestamps, not presentation or GPU timings. Each positive
// interval belongs to exactly one window; the closing timestamp starts the next.
class FrameTimeWindow {
 public:
  std::optional<WindowReport> Record(int64_t now_us) {
    ++total_;
    if (!started_ || now_us < last_us_) {
      run_start_us_ = now_us;
      started_ = true;
      start_us_ = last_us_ = now_us;
      samples_.clear();
      return std::nullopt;
    }
    if (now_us == last_us_) return std::nullopt;
    samples_.push_back(now_us - last_us_);
    last_us_ = now_us;
    const auto elapsed = now_us - start_us_;
    if (elapsed < 5'000'000) return std::nullopt;

    WindowReport report;
    report.elapsed_seconds = (now_us - run_start_us_) / 1e6;
    report.rate = samples_.size() * 1e6 / elapsed;
    report.worst_ms = *std::max_element(samples_.begin(), samples_.end()) / 1000.0;
    for (auto sample : samples_) report.hitches += sample > 50'000;
    // Mean duration of the slowest ceil(1% of intervals), inverted to FPS.
    const auto count = (samples_.size() + 99) / 100;
    const auto tail = samples_.end() - count;
    std::nth_element(samples_.begin(), tail, samples_.end());
    double sum = 0;
    for (auto it = tail; it != samples_.end(); ++it) sum += *it;
    report.low1 = count * 1e6 / sum;
    report.total = total_;
    samples_.clear();
    start_us_ = now_us;
    return report;
  }

 private:
  bool started_ = false;
  int64_t run_start_us_ = 0;
  int64_t start_us_ = 0;
  int64_t last_us_ = 0;
  uint64_t total_ = 0;
  std::vector<int64_t> samples_;
};

}  // namespace fable2::fpsmeter
