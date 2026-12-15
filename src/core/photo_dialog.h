// Native host settings panel, deliberately independent of the guest GameFace
// Lua service. The world thread owns guest camera writes.
#pragma once
#include "photo_input.h"
#include <imgui.h>
#include <rex/ui/imgui_dialog.h>
#include <cstdio>
namespace fable2::photomode {
class PhotoDialog final : public rex::ui::ImGuiDialog {
 public:
  explicit PhotoDialog(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}
 protected:
  void OnDraw(ImGuiIO& io) override {
    const auto now = FreezeSession::Clock::now();
    const auto epoch = worldthread::LoadEpoch();
    const auto req = Freeze().Get(epoch,now);
    if (!req.active || !req.interactive || io.DisplaySize.x <= 0 || io.DisplaySize.y <= 0) return;
    const float seconds = std::max(0.0f,std::chrono::duration<float>(req.deadline-now).count());
    if (!req.menu.open) {
      auto* draw = ImGui::GetForegroundDrawList();
      char hint[100];
      std::snprintf(hint,sizeof hint,"PHOTO MODE   %.0fs  |  F10 / Back: settings  |  Esc / Start: exit",seconds);
      draw->AddText(ImVec2(16,io.DisplaySize.y-32),IM_COL32(247,239,216,255),hint);
      return;
    }
    const float width = std::min(455.0f,std::max(200.0f,io.DisplaySize.x-32.0f));
    const float height = std::min(525.0f,std::max(100.0f,io.DisplaySize.y-32.0f));
    ImGui::SetNextWindowPos(ImVec2(16,16),ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(width,height),ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(0.94f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg,ImVec4(0.105f,0.09f,0.075f,0.96f));
    ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(0.96f,0.92f,0.82f,1));
    ImGui::PushStyleColor(ImGuiCol_Header,ImVec4(0.45f,0.31f,0.14f,0.8f));
    bool open = true;
    const bool scroll_selection = last_generation_ != req.generation || last_selected_ != req.menu.selected;
    last_generation_=req.generation;
    last_selected_=req.menu.selected;
    const bool draw = ImGui::Begin("Photo Mode##fable_photo",&open,ImGuiWindowFlags_NoCollapse);
    if (draw) {
      ImGui::Text("World frozen  |  %.0fs remaining",seconds);
      ImGui::TextWrapped("D-pad / mapped arrows: select and adjust. A: activate. F10 / Back: fly.");
      ImGui::Separator();
      for (unsigned i=0;i<kRowCount;++i) {
        const Row row=static_cast<Row>(i);
        const bool action=i>=static_cast<unsigned>(Row::Reset);
        ImGui::PushID(static_cast<int>(i));
        char value[64]{};
        const auto& l=req.lens;
        switch (row) {
          case Row::Fov: if (l.fov==0) std::snprintf(value,sizeof value,"Game"); else std::snprintf(value,sizeof value,"%.0f deg",l.fov); break;
          case Row::Dof: std::snprintf(value,sizeof value,"%s",l.dof==DofMode::Game?"Game":l.dof==DofMode::Off?"Off":"Focus"); break;
          case Row::Focus: std::snprintf(value,sizeof value,"%.2f m",l.focus); break;
          case Row::Range: std::snprintf(value,sizeof value,"%.2f m",l.range); break;
          case Row::Falloff: std::snprintf(value,sizeof value,"%.2f m",l.falloff); break;
          case Row::Strength: std::snprintf(value,sizeof value,"%.0f%%",l.strength*100); break;
          case Row::Roll: std::snprintf(value,sizeof value,"%.0f deg",req.adjustment.roll); break;
          case Row::Hud: std::snprintf(value,sizeof value,"%s",req.menu.hide_hud?"Hidden":"Visible"); break;
          default: break;
        }
        if (action) {
          if (ImGui::Selectable(kRowLabels[i],req.menu.selected==i))
            Freeze().MenuEdit(req.generation,epoch,now,row,1);
        } else {
          const float label_width=std::max(90.0f,ImGui::GetContentRegionAvail().x*0.46f);
          // A label click is just a visual selection; explicit controls edit.
          if (ImGui::Selectable(kRowLabels[i],req.menu.selected==i,0,ImVec2(label_width,0)))
            Freeze().MenuSelect(req.generation,epoch,now,row);
          ImGui::SameLine();
          if (ImGui::SmallButton("-")) Freeze().MenuEdit(req.generation,epoch,now,row,-1);
          ImGui::SameLine();
          ImGui::TextUnformatted(value);
          ImGui::SameLine();
          if (ImGui::SmallButton("+")) Freeze().MenuEdit(req.generation,epoch,now,row,1);
        }
        if (scroll_selection && req.menu.selected==i) ImGui::SetScrollHereY(0.5f);
        ImGui::PopID();
      }
      ImGui::Separator();
      ImGui::TextWrapped("HUD and lens are experimental; changes are scoped to the current photo session.");
    }
    ImGui::End();
    ImGui::PopStyleColor(3);
    if (!open) Freeze().MenuOpen(req.generation,epoch,now,false);
  }
 private:
  uint64_t last_generation_=0;
  unsigned last_selected_=0;
};
} // namespace fable2::photomode
