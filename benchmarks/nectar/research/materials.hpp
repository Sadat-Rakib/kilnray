#pragma once
#include <kilnray/dispersion.hpp>
#include "second/crown.hpp"
#include <kilnray/studio.hpp>

namespace lab {
using namespace kilnray;
using std::vector;
constexpr float spanY = 2.24f;
inline Finish berry(const Vertex &v, Kind k) {
  if (k == Accent)
    return {{.38, .118, .021}, {}, {1, .72, .42}, .36, .38, .28};
  auto skin = field(v.local * 165);
  float speckle = .96f + .085f * skin.value + .114f * noise(v.local * 31);
  return {V(.55, .0008, .0028) * speckle,
          skin.grad * .085f + field(v.local * 38).grad * .019f,
          {1, .84, .82},
          .31f + .065f * skin.value,
          .52f,
          .17f,
          0,
          .055f};
}
inline Finish smoothBerry(const Vertex &v, Kind k) {
  if (k == Accent)
    return berry(v, k);
  return {V(.528, .000768, .002688), {}, {1, .84, .82}, .31, .52, .17, 0, .055};
}
// Glints on a pebbled cuticle. Fine and coarse scales stay locked to object coordinates.
inline Finish macroBerry(const Vertex &v, Kind kind) {
  if (kind == Accent)
    return {{.51, .21, .035}, {}, {1, .82, .54}, .37, .42, .32};
  Field pores = field(v.local * 232), folds = field(v.local * 32);
  float freckles = .95f + .137f * pores.value + .19f * folds.value;
  float rough = .174f + .042f * pores.value + .029f * folds.value;
  return {V(.395, .00055, .0031) * freckles, pores.grad * .047f + folds.grad * .017f,
          {1, .81, .74}, rough, .86f, .235f, 0, .024f};
}
template<class Transport> struct GlassRig {
  const Mesh &mesh;
  Transport glass;
  vector<Softbox> lights;
  bool strip;
  explicit GlassRig(const Mesh &m, bool contrast = false) : mesh(m), strip(contrast) {
    auto panel = [&](V p, float w, float h, float flux) {
      lights.emplace_back(p, V{}, V(1), w, h, flux, 1, 0);
    };
    if (strip) {
      panel({-2.1, 3.2, 2.1}, .92, 4.8, 31);
      panel({3, 1, 1}, .16, 3.8, 5);
      panel({-2, -2, -2}, 3, .28, .44);
      return;
    }
    panel({-2, 3, 2}, .6, 4, 24);
    panel({3, 1, 1}, .25, 4, 15);
    panel({.85, 0, -3}, 1.1, 5, 1.5);
    panel({-2, -2, -2}, 3, .38, .76);
  }
  V trace(Ray ray, Hit hit, const Samples &, V bg) const {
    if (hit.id < 0)
      return bg;
    return glass.radiance(mesh, ray, hit, [&](V p, V d, int c) {
      float radiance = .00035f + .004f * sq(d.y) * float(c + 1);
      // Emissive rear diffusion panel. Its footprint is sampled along the exiting
      // direction, independently in each channel, rather than in screen space.
      if (strip && d.z < -.01f) {
        V q = p + d * ((-.64f - p.z) / d.z);
        float x = q.x + .015f * q.y;
        float window = ease(.014f, .082f, x) * ease(.41f, .19f, x);
        radiance += (1.12f - .06f * c) * window * ease(2.4f, 1.3f, abs(q.y));
      }
      for (auto &box : lights)
        radiance += box.silk(p, d, .032f);
      return radiance;
    });
  }
};

using GlassStudio = GlassRig<OpticalGlass>;
using CrownStudio = GlassRig<Crown>;

inline Studio fruitStudio(const Mesh &m, bool smooth, bool front) {
  Studio s(m, smooth ? smoothBerry : berry);
  s.ambient = {.048, .018, .024};
  if (front)
    s.lights.emplace_back(V(0, .1, 3.8), V{}, V(1), 4, 4, 31, .60, 0);
  else {
    s.lights.emplace_back(V(-2, 3.2, 1.88), V{}, V(1), 3, 2, 35, .68, 0);
    s.lights.emplace_back(V(1.7, 3, -1.45), V{}, V(1), 2.6, 1, 23, .63, 0);
  }
  return s;
}
// Angular sheen approximates light intercepted by a layer of fine fibres.
// This is not explicit fur geometry or a measured biological material.
struct MacroStudio {
  const Mesh &mesh;
  Studio base;
  explicit MacroStudio(const Mesh &m) : mesh(m), base(m, macroBerry) {
    base.ambient = {.012, .012, .024};
    base.lights.emplace_back(V(-1.53, 3.31, 1.61), V{}, V(1), 2.37, 2.41, 40, .85, .18);
    base.lights.emplace_back(V(.9, 3.1, -1.7), V{}, V(1), 2.1, 1.5, 23, .53, 0);
  }
  V trace(Ray ray, Hit hit, const Samples &s, V bg) const {
    V color = base.trace(ray, hit, s, bg);
    if (hit.id < 0 || mesh.faces[hit.id].kind != Gel)
      return color;
    Vertex v = mesh.sample(hit);
    V h = unit(V(-.48f, .94f, .23f));
    float grazing = p5(1.f - .84f * sat(abs(dot(v.n, ray.d))));
    float key = sat(dot(v.n, h) * .71f + .32f);
    float grain = ease(.015f, .74f, noise(v.local * 315));
    float veil = (.020f + 1.35f * grazing) * grain * key * ease(-.51f, .72f, v.p.y);
    // The underexposed side receives less neutral fill and more red bounce.
    return color * mix(V(.68, .46, .74), V(1), ease(-.51f, .47f, v.p.y)) +
           V(1, .82, .79) * veil;
  }
};
} // namespace lab
