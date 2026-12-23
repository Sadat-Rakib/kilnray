#pragma once
#include "sampling.hpp"
#include <atomic>
#include <fstream>
#include <string>
#include <thread>

namespace kilnray {
inline void save(const std::vector<V> &linear, int w, int h, const std::string &path) {
  std::ofstream out(path, std::ios::binary);
  out << "P6\n" << w << " " << h << "\n255\n";
  for (int i = 0; i < w * h; i++) {
    V c = linear[i];
    for (int j = 0; j < 3; j++)
      out.put(printChannel(c[j]));
  }
  out.close();
  if (!out)
    throw std::runtime_error("cannot write " + path);
}

// Orthographic square frame. Build the mesh before constructing the studio.
template <class Integrator>
inline void renderWith(const Mesh &scene, const Integrator &studio, V bg, float span, int width, int spp,
                   int workers, const std::string &path) {
  if (width < 1 || width > 8192 || spp < 1 || spp > 4096 || workers < 1 || workers > 128)
    throw std::out_of_range("outside render limits");
  const int height = width;
  const float scale = span / width;
  std::vector<V> linear(width * height);
  std::atomic<int> row = 0;
  auto work = [&]() {
    for (int y; (y = row++) < height;) {
      for (int x = 0; x < width; x++) {
        int index = y * width + x;
        linear[index] = samplePixel(scene, studio, bg, width, scale, x, y, spp);
      }
    }
  };
  std::vector<std::jthread> pool;
  for (int i = 1; i < workers; i++)
    pool.emplace_back(work);
  work();
  for (auto &t : pool)
    t.join();
  for (V c : linear)
    if (!std::isfinite(c.x + c.y + c.z))
      throw std::runtime_error("non-finite radiance");
  save(linear, width, height, path);
}
// Preserve the existing API while allowing experiments to share the sampler and BVH.
inline void render(const Mesh &scene, const Studio &studio, V bg, float span, int width, int spp,
                   int workers, const std::string &path) {
  renderWith(scene, studio, bg, span, width, spp, workers, path);
}
} // namespace kilnray
