// Native host settings panel, deliberately independent of the guest GameFace
// Lua service. The world thread owns guest camera writes.
#pragma once
#include "photo_input.h"
#include "photo_mode_font.h"
#include "photo_mode_icons.h"
#include "photo_capture.h"
#include <functional>
#include <exception>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif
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
  using PresenterProvider=std::function<rex::ui::Presenter*()>;
  PhotoDialog(rex::ui::ImGuiDrawer* drawer,PresenterProvider provider,std::filesystem::path folder)
      : ImGuiDialog(drawer),provider_(std::move(provider)),folder_(std::move(folder)) {}
 protected:
  void OnDraw(ImGuiIO& io) override {
    const auto now = FreezeSession::Clock::now();
    const auto epoch = worldthread::LoadEpoch();
    const auto req = Freeze().Get(epoch,now);
    if (!req.active || !req.interactive || io.DisplaySize.x <= 0 || io.DisplaySize.y <= 0) return;
    if (status_generation_!=req.generation) { status_.clear(); status_generation_=req.generation; }
    if (photo_focused.load()) {
      const auto serial=Freeze().TakeShot(req.generation,epoch,now);
      if (serial) {
        bool ok=false;
        try {
          const auto path=NextPhotoPath(folder_);
          const auto result=framecapture::CaptureGuestOutputToPath(provider_?provider_():nullptr,path,true);
          ok=result.ok;
          status_=ok?"Saved: "+Utf8Path(path.filename()):"Capture failed: "+result.error;
        } catch (const std::exception& e) { status_=std::string("Capture failed: ")+e.what(); }
        Freeze().FinishShot(req.generation,serial,worldthread::LoadEpoch(),FreezeSession::Clock::now(),ok);
        return; // Next draw uses a fresh session snapshot.
      }
    }
    DrawCinemaBars(io.DisplaySize,req.menu.cinema);
    DrawGuides(io.DisplaySize,req.menu.guide);
    const float seconds = std::max(0.0f,std::chrono::duration<float>(req.deadline-now).count());
    if (!req.menu.open) {
      auto* draw = ImGui::GetForegroundDrawList();
      char hint[160];
      if (req.expression.Busy()) std::snprintf(hint,sizeof hint,"EXPRESSION PREVIEW | %s",req.expression.Thaw()?"world running":"waiting for Lua");
      else if (req.shots.Remaining()) {
        const float countdown=std::max(0.0f,std::chrono::duration<float>(req.shots.Due()-now).count());
        std::snprintf(hint,sizeof hint,"CAPTURE %.1fs  |  %d remaining  |  F10 / Back: settings",countdown,req.shots.Remaining());
      } else std::snprintf(hint,sizeof hint,"PHOTO MODE %.0fs | F12 / X: capture | F10 / Back: settings | Esc / Start: exit",seconds);
      if (!status_.empty()) PhotoText(draw,ImVec2(16,io.DisplaySize.y-56),18,IM_COL32(247,239,216,255),status_.c_str());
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
        PhotoTextItem("Arrows: adjust   Z/Tab: pages   F10: fly",px*0.85f);
      } else {
        PhotoPrompt(gameicons::kDPad,"+","Adjust",px);
        ImGui::SameLine();
        PhotoPrompt(gameicons::kA,"A","Select",px);
        ImGui::SameLine();
        PhotoPrompt(gameicons::kBack,"<","Fly",px);
        PhotoPrompt(gameicons::kLB,"LB","Previous page",px*0.85f);
        ImGui::SameLine();
        PhotoPrompt(gameicons::kRB,"RB","Next page",px*0.85f);
      }
      ImGui::Separator();
      const auto page=RowPage(static_cast<Row>(req.menu.selected));
      if (ImGui::SmallButton("<##prev-page"))
        Freeze().MenuSelect(req.generation,epoch,now,static_cast<Row>(StepPage(req.menu.selected,-1)));
      ImGui::SameLine();
      PhotoTextItem(kPageLabels[static_cast<unsigned>(page)],px,IM_COL32(218,182,98,255));
      ImGui::SameLine();
      if (ImGui::SmallButton(">##next-page"))
        Freeze().MenuSelect(req.generation,epoch,now,static_cast<Row>(StepPage(req.menu.selected,1)));
      for (unsigned j=0;j<kPageCount;++j) {
        if (j && j!=3) ImGui::SameLine();
        ImGui::PushID(static_cast<int>(j));
        if (ImGui::SmallButton(kPageLabels[j]))
          Freeze().MenuSelect(req.generation,epoch,now,static_cast<Row>(FirstRow(static_cast<Page>(j))));
        ImGui::PopID();
      }
      ImGui::Separator();
      for (unsigned i=0;i<kRowCount;++i) {
        const Row row=static_cast<Row>(i);
        if (RowPage(row)!=page) continue;
        const bool action=i>=static_cast<unsigned>(Row::PlayExpression);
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
          case Row::Brightness: std::snprintf(value,sizeof value,"%.2fx",req.menu.grade.brightness); break;
          case Row::Gamma: std::snprintf(value,sizeof value,"%.2f",req.menu.grade.gamma); break;
          case Row::Tint: std::snprintf(value,sizeof value,"%.2f",req.menu.grade.tint); break;
          case Row::Warmth: std::snprintf(value,sizeof value,"%.2f",req.menu.grade.warmth); break;
          case Row::Expression: std::snprintf(value,sizeof value,"%s",kExpressions[req.menu.expression].label); break;
          case Row::ExpressionHold: std::snprintf(value,sizeof value,"%.1fs",req.menu.expression_hold_ms/1000.0f); break;
          case Row::TimeOfDay: { const int m=req.menu.environment.minutes; if (m<0) std::snprintf(value,sizeof value,"Game"); else std::snprintf(value,sizeof value,"%02d:%02d",m/60,m%60); break; }
          case Row::Guide: { constexpr const char* names[]={"Off","Thirds","Center","Frame"}; std::snprintf(value,sizeof value,"%s",names[static_cast<unsigned>(req.menu.guide)]); break; }
          case Row::Cinema: std::snprintf(value,sizeof value,"%s",kCinemaBarLabels[static_cast<unsigned>(req.menu.cinema)]); break;
          case Row::Delay: std::snprintf(value,sizeof value,"%ds",req.menu.shot.delay_seconds); break;
          case Row::Burst: std::snprintf(value,sizeof value,"%d",req.menu.shot.count); break;
          case Row::Interval: std::snprintf(value,sizeof value,"%.2fs",req.menu.shot.interval_ms/1000.0f); break;
          case Row::WorldIcons: std::snprintf(value,sizeof value,"%s",req.menu.hide_world_icons?"Hidden":"Visible"); break;
          default:
            if (row>=Row::Bloom && row<=Row::SunDisc) std::snprintf(value,sizeof value,"%.2fx",req.menu.environment.factors[i-static_cast<unsigned>(Row::Bloom)]);
            break;
        }
        const float available=ImGui::GetContentRegionAvail().x;
        const float label_width=action?available:std::max(80.0f,available*0.53f);
        const bool selected=req.menu.selected==i;
        const auto label_pos=ImGui::GetCursorScreenPos();
        if (ImGui::Selectable("##row",selected,0,ImVec2(label_width,px+4))) {
          if (action) {
            const bool ok=Freeze().MenuEdit(req.generation,epoch,now,row,1);
            if (row==Row::PlayExpression && !ok) status_="Expression refused: another preview/capture is pending or insufficient time";
            if (row==Row::Capture && !ok) status_="Capture already pending or insufficient session time";
            if (row==Row::CancelShot && ok) status_="Capture cancelled";
          }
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
      if (page==Page::World) {
        if (req.expression.Busy()) ImGui::TextWrapped("Expression preview: %s",req.expression.Thaw()?"world temporarily running":"waiting for Lua");
        ImGui::TextWrapped("Expressions must already be learned; the world advances briefly while posing.");
      }
      if (page==Page::Light)
        ImGui::TextWrapped("Environment preview is experimental; weather scales existing effects. Time requires the mapped guest clock and theme functions.");
      if (page==Page::Capture) {
        ImGui::TextWrapped("F12 / X: capture. Guides, cinema bars and host UI are not included in PNGs.");
        const auto folder=Utf8Path(folder_);
        ImGui::TextWrapped("Photos: %s",folder.c_str());
        const auto shortcut=PhotoShortcutLabel();
        ImGui::TextWrapped("Controller shortcut: %s",shortcut.c_str());
        const auto save_status=PhotoShortcutSaveStatus();
        if (!save_status.empty()) ImGui::TextWrapped("%s",save_status.c_str());
        if (PhotoShortcutRecording()) {
          ImGui::TextWrapped("Release controls; hold Guide or two of L3/R3/LB/RB for 350 ms. B: cancel. Timeout: 8 seconds.");
          if (ImGui::SmallButton("Cancel recording")) CancelPhotoShortcutRecording();
        }
#ifdef _WIN32
        if (ImGui::SmallButton("Open screenshots folder")) {
          std::error_code ec;
          std::filesystem::create_directories(folder_,ec);
          if (ec || reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",folder_.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
            status_="Could not open screenshots folder";
        }
#endif
      }
      if (!status_.empty()) ImGui::TextWrapped("%s",status_.c_str());
      if (page==Page::Colour) ImGui::TextWrapped("Color filters: D3D12 / Vulkan compute path (requires storage image support).");
    }
    ImGui::End();
    ImGui::PopStyleColor(3);
    if (!open) Freeze().MenuOpen(req.generation,epoch,now,false);
  }
 private:
  static void DrawCinemaBars(ImVec2 size,CinemaBars cinema) {
    const float bar=CinemaBarHeight(cinema,size.x,size.y);
    if (bar<=0) return;
    auto* draw=ImGui::GetForegroundDrawList();
    draw->AddRectFilled(ImVec2(0,0),ImVec2(size.x,bar),IM_COL32(0,0,0,255));
    draw->AddRectFilled(ImVec2(0,size.y-bar),size,IM_COL32(0,0,0,255));
  }
  static void DrawGuides(ImVec2 size,Guide guide) {
    if (guide==Guide::Off) return;
    auto* d=ImGui::GetForegroundDrawList();
    auto line=[&](float x,float y,float X,float Y) {
      d->AddLine(ImVec2(x*size.x,y*size.y),ImVec2(X*size.x,Y*size.y),IM_COL32(0,0,0,120),3);
      d->AddLine(ImVec2(x*size.x,y*size.y),ImVec2(X*size.x,Y*size.y),IM_COL32(245,235,210,180),1);
    };
    if (guide==Guide::Thirds) {
      for(float p:{1.0f/3,2.0f/3}) { line(p,0,p,1); line(0,p,1,p); }
    } else if (guide==Guide::Center) { line(.45f,.5f,.55f,.5f); line(.5f,.43f,.5f,.57f); }
    else if (guide==Guide::Frame) { line(.05f,.05f,.95f,.05f); line(.95f,.05f,.95f,.95f); line(.95f,.95f,.05f,.95f); line(.05f,.95f,.05f,.05f); }
  }
  PresenterProvider provider_;
  std::filesystem::path folder_;
  std::string status_;
  uint64_t status_generation_=0;
  uint64_t last_generation_=0;
  unsigned last_selected_=0;
};
} // namespace fable2::photomode
