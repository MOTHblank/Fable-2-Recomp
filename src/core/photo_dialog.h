// Native host settings panel, deliberately independent of the guest GameFace
// Lua service. The world thread owns guest camera writes.
#pragma once
#include "photo_input.h"
#include "photo_mode_font.h"
#include "photo_mode_icons.h"
#include <imgui.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/cvar.h>
#include <cstdio>
namespace fable2::photomode {
inline void PhotoText(ImDrawList* draw,ImVec2 pos,float px,ImU32 color,const char* text) {
  if (gamefont::AnyReady()) gamefont::Draw(draw,pos,px,px>=26?32:24,color,text);
  else draw->AddText(ImGui::GetFont(),px,pos,color,text);
}
inline void PhotoTextItem(const char* text,float px,ImU32 color=IM_COL32(240,230,204,255)) {
  const float w=gamefont::AnyReady()?gamefont::Measure(text,px,px>=26?32:24):ImGui::CalcTextSize(text).x*px/ImGui::GetFontSize();
  const auto pos=ImGui::GetCursorScreenPos();
  ImGui::Dummy(ImVec2(w,px+2));
  PhotoText(ImGui::GetWindowDrawList(),pos,px,color,text);
}
inline void PhotoPrompt(int icon,const char* fallback,const char* label,float px) {
  const auto pos=ImGui::GetCursorScreenPos();
  auto* draw=ImGui::GetWindowDrawList();
  ImGui::Dummy(ImVec2(px,px));
  if (gameicons::Ready(icon)) gameicons::Draw(draw,icon,pos,px);
  else {
    draw->AddRectFilled(pos,ImVec2(pos.x+px,pos.y+px),IM_COL32(75,62,44,255),4);
    draw->AddText(pos,IM_COL32(240,230,204,255),fallback);
  }
  ImGui::SameLine(0,5);
  PhotoTextItem(label,px);
}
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
      PhotoText(draw,ImVec2(16,io.DisplaySize.y-32),18,IM_COL32(247,239,216,255),hint);
      return;
    }
    const float scale = std::clamp(io.DisplaySize.y/720.0f,0.75f,1.35f);
    const float px=20.0f*scale;
    const float width = std::min(570.0f*scale,std::max(200.0f,io.DisplaySize.x-32.0f));
    const float height = std::min(620.0f*scale,std::max(100.0f,io.DisplaySize.y-32.0f));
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
    const bool draw = ImGui::Begin("Photo Mode##fable_photo",&open,ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoTitleBar);
    if (draw) {
      PhotoTextItem("PHOTO MODE",30.0f*scale,IM_COL32(218,182,98,255));
      char timer[64]; std::snprintf(timer,sizeof timer,"World frozen  |  %.0fs remaining",seconds);
      PhotoTextItem(timer,px);
      if (rex::cvar::GetFlagByName("input_prompt_keyboard")=="true") {
        PhotoTextItem("Arrows: adjust   F10: fly   Esc: exit",px*0.85f);
      } else {
        PhotoPrompt(gameicons::kDPad,"+","Adjust",px);
        ImGui::SameLine();
        PhotoPrompt(gameicons::kA,"A","Select",px);
        ImGui::SameLine();
        PhotoPrompt(gameicons::kBack,"<","Fly",px);
      }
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
          case Row::Filter: std::snprintf(value,sizeof value,"%s",kFilters[req.menu.grade.preset].name); break;
          case Row::FilterStrength: std::snprintf(value,sizeof value,"%.0f%%",req.menu.grade.strength*100); break;
          case Row::Exposure: std::snprintf(value,sizeof value,"%.2fx",req.menu.grade.exposure); break;
          case Row::Saturation: std::snprintf(value,sizeof value,"%.2fx",req.menu.grade.saturation); break;
          case Row::Contrast: std::snprintf(value,sizeof value,"%.2fx",req.menu.grade.contrast); break;
          case Row::Gamma: std::snprintf(value,sizeof value,"%.2f",req.menu.grade.gamma); break;
          case Row::Warmth: std::snprintf(value,sizeof value,"%.2f",req.menu.grade.warmth); break;
          case Row::WorldIcons: std::snprintf(value,sizeof value,"%s",req.menu.hide_world_icons?"Hidden":"Visible"); break;
          default: break;
        }
        const float available=ImGui::GetContentRegionAvail().x;
        const float label_width=action?available:std::max(80.0f,available*0.53f);
        const bool selected=req.menu.selected==i;
        const auto label_pos=ImGui::GetCursorScreenPos();
        if (ImGui::Selectable("##row",selected,0,ImVec2(label_width,px+4))) {
          if (action) Freeze().MenuEdit(req.generation,epoch,now,row,1);
          else Freeze().MenuSelect(req.generation,epoch,now,row);
        }
        auto* drawlist=ImGui::GetWindowDrawList();
        drawlist->PushClipRect(label_pos,ImVec2(label_pos.x+label_width,label_pos.y+px+4),true);
        PhotoText(drawlist,label_pos,px,selected?IM_COL32(218,182,98,255):IM_COL32(240,230,204,255),kRowLabels[i]);
        drawlist->PopClipRect();
        if (!action) {
          ImGui::SameLine();
          if (ImGui::SmallButton("-")) Freeze().MenuEdit(req.generation,epoch,now,row,-1);
          ImGui::SameLine();
          if (ImGui::SmallButton("+")) Freeze().MenuEdit(req.generation,epoch,now,row,1);
          ImGui::SameLine();
          PhotoTextItem(value,px);
        }
        if (scroll_selection && req.menu.selected==i) ImGui::SetScrollHereY(0.5f);
        ImGui::PopID();
      }
      ImGui::Separator();
      ImGui::TextWrapped("Color filters: D3D12 only (requires typed UAV support). HUD, markers and lens are experimental.");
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
