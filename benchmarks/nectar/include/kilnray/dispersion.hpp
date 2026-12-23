#pragma once
#include "mesh.hpp"

namespace kilnray {
// Thin spectral approximation: independent samples at three representative wavelengths.
// Requires smooth, outward-facing normals and closed, non-overlapping shells in air.
struct OpticalGlass {
  V index{1.486f, 1.52f, 1.57f};
  V absorption{.14f, .08f, .045f};
  int bounces = 8;

  template <class Environment>
  V radiance(const Mesh &mesh, Ray ray, Hit hit, Environment env) const {
    if (hit.id < 0)
      return {};
    auto channel = [&](int c) {
      Ray path = ray;
      Hit h = hit;
      float energy = 1, sum = 0;
      bool inside = false;
      for (int i = 0; i < bounces && energy > .0005f; ++i) {
        V p = path.at(h.t), n = mesh.normal(h);
        if (dot(n, path.d) > 0)
          n = -n;
        if (inside)
          energy *= expf(-absorption[c] * h.t);
        V reflected = reflect(path.d, n);
        V transmitted = refract(path.d, n, inside ? index[c] : 1.f / index[c]);
        if (dot(transmitted, transmitted) < .5f) {
          path.d = reflected; // Total internal reflection.
        } else {
          float r0 = sq((1 - index[c]) / (1 + index[c]));
          float cosine = inside ? -dot(transmitted, n) : -dot(path.d, n);
          float fresnel = r0 + (1 - r0) * p5(1 - sat(cosine));
          if (!inside)
            sum += energy * fresnel * env(p, reflected, c);
          energy *= 1 - fresnel; // Neglect the weak internal secondary branch.
          path.d = unit(transmitted);
          inside = !inside;
        }
        path.o = p + path.d * (eps * 2);
        h = mesh.trace(path);
        if (h.id < 0) {
          if (!inside)
            sum += energy * env(p, path.d, c);
          break;
        }
      }
      return sum;
    };
    return {channel(0), channel(1), channel(2)};
  }
};
} // namespace kilnray
