// SDK-independent photo filter settings and color matrix.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace fable2::photomode {
struct Grade {
  unsigned preset=0;
  float strength=1, exposure=1, saturation=1, contrast=1, gamma=1, warmth=0, tint=0, brightness=1;
};
struct Filter {
  const char* name;
  float sat, exposure, contrast, gamma, warmth, tone;
  std::array<float,3> tint;
  float balance=0;
  std::array<float,3> shadows{}, highlights{}, fade{};
  float fade_amount=0;
};
// IDs 0–7 remain stable for existing console scripts. Additional looks and
// split-toning values adapted from upstream photo mode (#169).
inline constexpr std::array<Filter,21> kFilters{{
  {"Original",1,1,1,1,0,0,{1,1,1}},
  {"Black and white",0,1,1.12f,1,0,0,{1,1,1}},
  {"Noir",0,1,1.45f,0.95f,0,0,{1,1,1}},
  {"Sepia",1,1,1.05f,0.95f,0,1,{1.1f,0.86f,0.62f},0,{},{},{.25f,.18f,.10f},.06f},
  {"Golden hour",1.12f,1.05f,1.05f,0.95f,0.55f,0,{1,1,1},.05f,{.02f,0,-.02f},{.08f,.04f,-.05f}},
  {"Cool night",0.7f,0.9f,1.08f,1.12f,-0.6f,0,{1,1,1},.05f,{-.02f,0,.06f},{0,.02f,.05f},{.02f,.03f,.08f},.05f},
  {"Vintage",0.7f,1,0.9f,1,0.35f,0,{1,1,1},0,{.03f,.01f,-.02f},{.04f,.02f,-.03f},{.22f,.18f,.12f},.12f},
  {"Vivid",1.5f,1,1.12f,1,0,0,{1,1,1}},
  {"Cyanotype",1,1,1.10f,1,0,1,{.62f,.86f,1.18f},0,{0,0,.02f},{},{.05f,.10f,.20f},.06f},
  {"Faded film",.72f,1,.82f,.95f,.05f,0,{1,1,1},0,{0,.02f,.04f},{.02f,.01f,0},{.20f,.20f,.22f},.16f},
  {"Teal and orange",1.15f,1,1.12f,1,0,0,{1,1,1},0,{-.07f,.03f,.09f},{.10f,.03f,-.07f}},
  {"Dusk",.95f,1,1.05f,1.08f,.20f,0,{1,1,1},.25f,{0,-.02f,.06f},{.08f,.02f,-.02f}},
  {"Pastel",.60f,1,.80f,.85f,.05f,0,{1,1,1},.05f,{.02f,0,.04f},{},{.95f,.92f,.95f},.12f},
  {"Dreamy",.90f,1,.85f,.85f,.10f,0,{1,1,1},.15f,{.02f,0,.04f},{.04f,.02f,.03f},{1,.93f,.95f},.10f},
  {"Polaroid",.85f,1,.90f,.95f,.15f,0,{1,1,1},0,{0,.03f,.05f},{.05f,.03f,-.03f},{.95f,.92f,.84f},.08f},
  {"Kodachrome",1.35f,1,1.15f,1,.12f,0,{1,1,1},0,{0,0,.02f},{.03f,.01f,-.03f}},
  {"Cross-process",1.20f,1,1.25f,1,0,0,{1,1,1},-.15f,{0,.04f,.10f},{.08f,.08f,-.10f}},
  {"Matte",.85f,1,.85f,1,0,0,{1,1,1},0,{},{},{.12f,.12f,.12f},.14f},
  {"Bleach bypass",.35f,1,1.35f,.92f,0,0,{1,1,1}},
  {"High key",.90f,1,.85f,.72f,0,0,{1,1,1},0,{},{},{1,1,1},.06f},
  {"Low key",.90f,1,1.30f,1.12f,0,0,{1,1,1}}
}};
inline bool ValidGrade(const Grade& g) {
  const auto bounded=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
  return g.preset<kFilters.size() && bounded(g.strength,0,1) && bounded(g.exposure,0.25f,4) &&
      bounded(g.saturation,0,2) && bounded(g.contrast,0.25f,2) && bounded(g.gamma,0.25f,3) && bounded(g.warmth,-1,1) && bounded(g.tint,-1,1) && bounded(g.brightness,0.4f,2.5f);
}
struct GradeMatrix {
  bool enabled=false;
  std::array<std::array<float,3>,3> rows{{{1,0,0},{0,1,0},{0,0,1}}};
  float contrast=1,gamma=1;
  std::array<float,4> shadows{0,0,0,.4f}, highlights{}, fade{};
};
inline GradeMatrix BuildGrade(const Grade& g) {
  GradeMatrix out;
  if (!ValidGrade(g)) return out;
  const auto& f=kFilters[g.preset];
  const auto mix=[&](float a,float b){return a+(b-a)*g.strength;};
  const float sat=mix(1,f.sat)*g.saturation, exp=mix(1,f.exposure)*g.exposure;
  const float warm=mix(0,f.warmth)+g.warmth,tone=f.tone*g.strength;
  const float tint=f.balance*g.strength+g.tint;
  const float wb[3]={1+0.1f*warm+.03f*tint,1-.06f*tint,1-0.1f*warm+.03f*tint};
  constexpr float luma[3]={0.2126f,0.7152f,0.0722f};
  out.contrast=mix(1,f.contrast)*g.contrast;
  out.gamma=mix(1,f.gamma)*g.gamma;
  // Upstream brightness is a midtone lift, not an exposure multiplier.
  // Preserve existing gamma behavior exactly for the neutral default.
  if (g.brightness!=1) out.gamma=std::clamp(out.gamma/g.brightness,0.2f,5.0f);
  for (unsigned i=0;i<3;++i)
    for(unsigned j=0;j<3;++j)
      out.rows[i][j]=exp*wb[i]*((1-tone)*((1-sat)*luma[j]+(i==j?sat:0))+tone*f.tint[i]*luma[j]);
  for (unsigned i=0;i<3;++i) {
    out.shadows[i]=f.shadows[i]*g.strength;
    out.highlights[i]=f.highlights[i]*g.strength;
    out.fade[i]=f.fade[i];
  }
  out.fade[3]=f.fade_amount*g.strength;
  out.enabled=(g.preset!=0&&g.strength!=0)||g.exposure!=1||g.saturation!=1||g.contrast!=1||g.gamma!=1||g.warmth!=0||g.tint!=0||g.brightness!=1;
  return out;
}
} // namespace fable2::photomode
