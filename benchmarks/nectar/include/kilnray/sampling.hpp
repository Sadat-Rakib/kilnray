#pragma once
#include "studio.hpp"

namespace kilnray {
inline unsigned char printChannel(float x) {
  // Toe and shoulder in scene-linear light; transform to sRGB once.
  x = max(x, 0.f);
  if (x > .56f)
    x = 1 - .44f * expf(-((x - .56f) / .44f));
  float srgb = x < .0031308f ? 12.92f * x : 1.055f * powf(x, 1 / 2.4f) - .055f;
  return std::clamp(int(255 * srgb + .5f), 0, 255);
}
// Assumes a validated square frame. Call once per pixel, independent of the scheduler.
template <class Integrator>
inline V samplePixel(const Mesh &scene, const Integrator &studio, V bg, int width, float scale,
                     int x, int y, int spp) {
  const int index = y * width + x;
  V sum;
  for (int j = 0; j < spp; j++) {
    Samples s{hash32(index), j};
    Ray r{{(x + s.at(0) - width * .5f) * scale, (width * .5f - y - s.at(1)) * scale, 5},
          {0, 0, -1}};
    if constexpr (requires { studio.primary(r, s); })
      r = studio.primary(r, s);
    Hit hit = scene.trace(r);
    V light = studio.trace(r, hit, s, bg);
    sum += vmin(light, 10);
  }
  return sum / float(spp);
}
} // namespace kilnray
