#pragma once
#include <kilnray/studio.hpp>

namespace lab {
using namespace kilnray;
// An absolute pose of the whole light rig, never of the fruit/camera. Restore
// the original panel data first so dragging back to 0 has no numerical drift.
struct LightFrame {
  std::vector<Softbox> canonical;
  V ambient{};
  float rotation=0;
  void bind(const Studio& base) { canonical=base.lights; ambient=base.ambient; }
  V local(V v) const { return rotation==0?v:turn(v,-rotation); }
  V world(V v) const { return rotation==0?v:turn(v,rotation); }
  void set(Studio& base,int degrees,int percent) {
    rotation=float(degrees)*pi/180.f;
    const float power=percent/100.f;
    base.lights=canonical;
    base.ambient=ambient*power;
    base.bounceGain=power;
    for(auto& box:base.lights){
      box.p=world(box.p);box.normal=world(box.normal);
      box.axis=world(box.axis);box.up=world(box.up);
      box.power*=power;
    }
  }
};
}
