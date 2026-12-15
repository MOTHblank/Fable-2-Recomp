// SDK-independent photo filter settings and color matrix.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace fable2::photomode {
struct Grade {
  unsigned preset=0;
  float strength=1, exposure=1, saturation=1, contrast=1, gamma=1, warmth=0;
};
struct Filter { const char* name; float sat, exposure, contrast, gamma, warmth, tone; std::array<float,3> tint; };
inline constexpr std::array<Filter,8> kFilters{{
  {"Original",1,1,1,1,0,0,{1,1,1}},
  {"Black and white",0,1,1.12f,1,0,0,{1,1,1}},
  {"Noir",0,1,1.45f,0.95f,0,0,{1,1,1}},
  {"Sepia",1,1,1.05f,0.95f,0,1,{1.1f,0.86f,0.62f}},
  {"Golden hour",1.12f,1.05f,1.05f,0.95f,0.55f,0,{1,1,1}},
  {"Cool night",0.7f,0.9f,1.08f,1.12f,-0.6f,0,{1,1,1}},
  {"Vintage",0.7f,1,0.9f,1,0.35f,0,{1,1,1}},
  {"Vivid",1.5f,1,1.12f,1,0,0,{1,1,1}}
}};
inline bool ValidGrade(const Grade& g) {
  const auto bounded=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
  return g.preset<kFilters.size() && bounded(g.strength,0,1) && bounded(g.exposure,0.25f,4) &&
      bounded(g.saturation,0,2) && bounded(g.contrast,0.25f,2) && bounded(g.gamma,0.25f,3) && bounded(g.warmth,-1,1);
}
struct GradeMatrix {
  bool enabled=false;
  std::array<std::array<float,3>,3> rows{{{1,0,0},{0,1,0},{0,0,1}}};
  float contrast=1,gamma=1;
};
inline GradeMatrix BuildGrade(const Grade& g) {
  GradeMatrix out;
  if (!ValidGrade(g)) return out;
  const auto& f=kFilters[g.preset];
  const auto mix=[&](float a,float b){return a+(b-a)*g.strength;};
  const float sat=mix(1,f.sat)*g.saturation, exp=mix(1,f.exposure)*g.exposure;
  const float warm=mix(0,f.warmth)+g.warmth,tone=f.tone*g.strength;
  const float wb[3]={1+0.1f*warm,1,1-0.1f*warm};
  constexpr float luma[3]={0.2126f,0.7152f,0.0722f};
  out.contrast=mix(1,f.contrast)*g.contrast;
  out.gamma=mix(1,f.gamma)*g.gamma;
  for (unsigned i=0;i<3;++i)
    for(unsigned j=0;j<3;++j)
      out.rows[i][j]=exp*wb[i]*((1-tone)*((1-sat)*luma[j]+(i==j?sat:0))+tone*f.tint[i]*luma[j]);
  out.enabled=(g.preset!=0&&g.strength!=0)||g.exposure!=1||g.saturation!=1||g.contrast!=1||g.gamma!=1||g.warmth!=0;
  return out;
}
} // namespace fable2::photomode
