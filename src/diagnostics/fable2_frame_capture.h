// fable_2 - Frame capture: save the game's rendered frame as a PNG file.
//
// Used by the remote control server's `screenshot` command (see
// src/input/remote_control_server.h) so an external AI harness can "see" the
// game.
//
// HOW IT WORKS
// We ask the renderer's presenter to read back the guest output texture - the
// exact frame the game just rendered, still in GPU memory - via
// Presenter::CaptureGuestOutput(). The SDK performs a device-side
// CopyTextureRegion into a readback buffer, awaits the fence, and hands us the
// pixels as an 8-bit R8G8B8X8 image (see rex::ui::RawImage). We drop the
// unused alpha lane and encode the result as a PNG with a small self-contained
// writer (stored / uncompressed zlib deflate blocks, so there is no dependency
// on GDI+, libpng, or any codec DLL).
//
// WHY THIS (instead of a screen/window capture)
//  - It reads the game's OWN rendered frame, so it is exactly "the on-screen
//    frame" and is isolated from every other window: occluding windows, the
//    taskbar, and other monitors never appear in the picture. This is the
//    robust behavior we want from a screenshot, and it holds even while other
//    windows cover the game.
//  - It is backend-agnostic: both the D3D12 and Vulkan presenters implement
//    CaptureGuestOutput, so it works for --gpu_plugin=xenos and
//    --gpu_plugin=xenos-vulkan alike.
//  - It is reliable in this (virtualized / headless) environment: it never
//    touches the display or DWM, whose redirection-surface readback is
//    flaky there (foreground windows come back black). Reading the guest
//    output straight from GPU memory is not affected by that.
//  - The captured frame is the guest output at the guest's native resolution
//    (e.g. 1920x1080), before any host-side scaling / letterboxing, so it is
//    the true game frame.
//
// COST
// A capture is one GPU-to-CPU readback plus a ~15 MB write; it blocks the
// caller for well under a second. That is fine for the remote-control debug
// channel, which is otherwise idle.

#pragma once

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include <rex/ui/presenter.h>
#include "frame_capture_png.h"

namespace fable2::framecapture {

struct Result {
  bool ok = false;
  std::string error;
  int width = 0;
  int height = 0;
  int64_t bytes = 0;  // PNG file size
  int avg_luma = 0;   // 0..255 mean brightness of the captured frame (diag)
  bool looked_black = false;
};

// Captures the game's currently rendered frame (the guest output, at the
// guest's native resolution) from `presenter` and writes it as a PNG to
// `utf8_path` (UTF-8; parent directories are created).
//
// `presenter` is the renderer presenter attached to the game window (either
// the D3D12 or Vulkan presenter). Pass nullptr to report "no presenter". The
// call blocks until the GPU readback completes (well under a second).
inline Result CaptureGuestOutputToPath(rex::ui::Presenter* presenter,
                                      const std::filesystem::path& out, bool exclusive=false) {
  Result r;
  auto fail = [&](std::string err) -> Result {
    r.ok = false;
    r.error = std::move(err);
    return r;
  };

  if (!presenter)
    return fail("no graphics presenter available (game not running?)");

  rex::ui::RawImage image;
  if (!presenter->CaptureGuestOutput(image) || image.data.empty())
    return fail("could not read the game's rendered frame (no frame captured yet)");
  if (image.width>8192 || image.height>8192 || uint64_t(image.width)*image.height>16777216u)
    return fail("captured frame exceeds photo size limit");
  const int w = static_cast<int>(image.width);
  const int h = static_cast<int>(image.height);
  if (w < 4 || h < 4)
    return fail("captured frame is empty or too small");
  const size_t row_bytes=size_t(w)*4;
  if (image.stride<row_bytes || image.data.size()<row_bytes ||
      size_t(h-1)>(image.data.size()-row_bytes)/image.stride)
    return fail("invalid captured frame stride or data length");

  // 1) Convert R8G8B8X8 (stride = width*4) to 24-bit RGB.
  std::vector<uint8_t> rgb(static_cast<size_t>(w) * static_cast<size_t>(h) * 3);
  for (int y = 0; y < h; ++y) {
    const uint8_t* s = image.data.data() + static_cast<size_t>(y) * image.stride;
    uint8_t* d = rgb.data() + static_cast<size_t>(y) * w * 3;
    for (int x = 0; x < w; ++x) {
      d[x * 3 + 0] = s[x * 4 + 0];  // R
      d[x * 3 + 1] = s[x * 4 + 1];  // G
      d[x * 3 + 2] = s[x * 4 + 2];  // B
    }
  }

  // 2) Encode + save the PNG.
  if (!detail::WritePngRgb(out, w, h, rgb.data(),exclusive))
    return fail("could not write the PNG file");

  std::error_code ec;
  const auto bytes=std::filesystem::file_size(out,ec);
  r.bytes=ec?0:static_cast<int64_t>(bytes);

  // 3) Brightness diagnostic (catch a black/empty capture).
  uint64_t luma_sum = 0;
  const int step = (w * h) / 200000 + 1;  // ~200k samples max
  for (int i = 0; i < w * h; i += step) {
    const uint8_t* p = rgb.data() + static_cast<size_t>(i) * 3;
    luma_sum += (p[0] * 77u + p[1] * 150u + p[2] * 29u) / 256u;
  }
  const int samples = (w * h + step - 1) / step;
  r.avg_luma = static_cast<int>(luma_sum / static_cast<uint64_t>(samples));
  r.looked_black = (r.avg_luma < 4);

  r.ok = true;
  r.width = w;
  r.height = h;
  return r;
}

inline Result CaptureGuestOutputToPng(rex::ui::Presenter* presenter,const std::string& utf8_path) {
  return CaptureGuestOutputToPath(presenter,std::filesystem::u8path(utf8_path));
}

}  // namespace fable2::framecapture
