// UI-thread photo capture: no detached worker may outlive the presenter.
#pragma once
#include "../diagnostics/fable2_frame_capture.h"
#include <atomic>
#include <chrono>
#include <filesystem>
#include <string>
namespace fable2::photomode {
inline std::string Utf8Path(const std::filesystem::path& path) {
  const auto u=path.u8string();
  return std::string(u.begin(),u.end());
}
inline std::filesystem::path NextPhotoPath(const std::filesystem::path& dir) {
  static std::atomic<uint64_t> counter{0};
  const auto stamp=std::chrono::duration_cast<std::chrono::microseconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
  return dir/("photo-"+std::to_string(stamp)+"-"+std::to_string(++counter)+".png");
}
} // namespace fable2::photomode
