#pragma once
#include <algorithm>
#include <cmath>
#include <span>
#include <stdexcept>
#include <vector>

namespace kilnray {
// Orthographic splat depth, in normalized view space. Larger z is closer.
// Keep the previous depth if a projected sphere is behind it.
struct Sphere {
  double x, y, z, r2;
};
inline void sphereDepth(std::span<const Sphere> spheres, std::span<double> depth, int width,
                        int height, double shiftPixels = 0) {
  if (width < 1 || height < 1 || width > 16384 || height > 16384 ||
      depth.size() != size_t(width * height) || !std::isfinite(shiftPixels))
    throw std::invalid_argument("invalid depth viewport");
  const double scale = height * .5;
  const auto bound = [](double v, int limit) { return int(std::clamp(v, 0., double(limit))); };
  for (const Sphere &b : spheres) {
    if (b.r2 < 0 || !std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.z) ||
        !std::isfinite(b.r2))
      throw std::invalid_argument("invalid sphere");
    const double r = std::sqrt(b.r2) * scale;
    const double cx = b.x * scale + width * .5 - shiftPixels, cy = b.y * scale + height * .5;
    const int left = bound(cx - r - 1, width), right = bound(cx + r + 2, width);
    const int bottom = bound(cy - r - 1, height), top = bound(cy + r + 2, height);
    for (int j = bottom; j < top; ++j) {
      double dy = (j - height * .5) / scale - b.y;
      for (int i = left; i < right; ++i) {
        double dx = (i - width * .5 + shiftPixels) / scale - b.x;
        double d = b.r2 - dx * dx - dy * dy;
        if (d >= 0) {
          double &z = depth[j * width + i];
          z = std::max(z, b.z + std::sqrt(d));
        }
      }
    }
  }
}
} // namespace kilnray
