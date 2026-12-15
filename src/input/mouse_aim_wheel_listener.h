// Observe SDL wheel events without consuming them (ImGui and SDK retain input).
#pragma once
#include "mouse_aim_runtime.h"
#include <rex/ui/ui_event.h>
#include <rex/ui/window_listener.h>
#include <rex/input/mnk/mnk_input_driver.h>

namespace fable2::mouseaim {
class WheelListener final : public rex::ui::WindowInputListener {
 public:
  void OnMouseWheel(rex::ui::MouseEvent& event) override {
    static_assert(rex::ui::MouseEvent::kScrollPerDetent==WheelQueue::kDetent);
    if (!event.scroll_y() || !Allowed() || !rex::input::mnk::IsMouseLookActive()) return;
    const auto cfg=GetSettings();
    if (cfg.mouse_aim_release && cfg.mouse_aim_wheel && Current(cfg))
      FeedWheelLive(cfg,worldthread::LoadEpoch(),event.scroll_y());
  }
};
} // namespace fable2::mouseaim
