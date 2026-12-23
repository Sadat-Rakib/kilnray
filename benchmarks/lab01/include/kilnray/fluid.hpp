#pragma once
#include "math.hpp"
#include <stdexcept>

namespace kilnray {
// Experimental unilateral density constraints for free surfaces. See Macklin & Müller,
// Position Based Fluids (2013). Uses a compact cubic kernel and a finite tank.
// Particles have equal mass; spacing determines rest density on a cubic lattice.
class Fluid {
  float h, rest = 0;
  int side;
  std::vector<int> head, next;
  std::vector<float> lambda;
  std::vector<V> delta, predicted;
  // Optional reuse within a single Jacobi pass. Invalidate on every position update.
  struct Neighbor {
    int index;
    float weight;
    V gradient;
  };
  static constexpr size_t capacity = 40;
  bool cached;
  std::vector<std::array<Neighbor, capacity>> links;
  std::vector<int> counts;
  template <class F> void reuse(int i, F f) const {
    if (!cached || counts[i] < 0)
      return neighbors(i, f);
    for (int k = 0; k < counts[i]; ++k) {
      const auto &e = links[i][k];
      f(e.index, e.weight, e.gradient);
    }
  }

  float weight(float q2) const {
    float s = max(0.f, 1 - q2);
    return s * s * s;
  }
  V clampTank(V p) const { return vmin(vmax(p, -1.05f), 1.05f); }
  int cell(V p) const {
    auto index = [&](float x) { return int((x + 1.05f) / h) + 1; };
    return index(p.x) + side * (index(p.y) + side * index(p.z));
  }
  void rebuild() {
    std::fill(head.begin(), head.end(), -1);
    for (int i = 0; i < int(predicted.size()); ++i) {
      auto &first = head[cell(predicted[i])];
      next[i] = first;
      first = i;
    }
  }
  template <class F> void neighbors(int i, F f) const {
    int first = cell(predicted[i]);
    for (int z = -1; z <= 1; ++z)
      for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x) {
          for (int j = head[first + x + side * (y + side * z)]; j >= 0; j = next[j]) {
            V d = (predicted[i] - predicted[j]) / h;
            float q2 = dot(d, d);
            if (q2 < 1)
              f(j, weight(q2), d * (-6 * sq(1 - q2) / rest));
          }
        }
  }
  float solve(bool apply) {
    rebuild();
    float peak = 0;
#ifdef _OPENMP
#pragma omp parallel for schedule(static) reduction(max : peak) if (cached)
#endif
    for (int i = 0; i < int(predicted.size()); ++i) {
      float density = 0, norm = 0;
      V self;
      size_t n = 0;
      neighbors(i, [&](int j, float w, V g) {
        if (cached && n < capacity)
          links[i][n] = {j, w, g};
        ++n;
        density += w;
        self += g;
        norm += dot(g, g);
      });
      if (cached)
        counts[i] = n <= capacity ? int(n) : -1;
      float excess = max(0.f, density / rest - 1);
      peak = max(peak, excess);
      lambda[i] = -excess / (dot(self, self) + norm + .025f);
    }
    if (!apply)
      return peak;
#ifdef _OPENMP
#pragma omp parallel for schedule(static) if (cached)
#endif
    for (int i = 0; i < int(predicted.size()); ++i) {
      V sum;
      reuse(i, [&](int j, float, V g) { sum += g * (lambda[i] + lambda[j]); });
      delta[i] = sum * (h * .72f);
    }
    for (size_t i = 0; i < predicted.size(); ++i)
      predicted[i] = clampTank(predicted[i] + delta[i]);
    return peak;
  }

public:
  struct Stats {
    float before, after;
  };
  explicit Fluid(float spacing, bool cache = false) : cached(cache) {
    if (!(spacing >= .018f && spacing <= .3f))
      throw std::invalid_argument("fluid spacing");
    h = 1.85f * spacing;
    side = int(2.1f / h) + 4;
    head.resize(side * side * side);
    for (int i = -1; i <= 1; ++i)
      for (int j = -1; j <= 1; ++j)
        for (int k = -1; k <= 1; ++k)
          rest += weight((i * i + j * j + k * k) * sq(spacing / h));
  }
  Stats step(std::vector<V> &p, std::vector<V> &v, float dt, int iterations, V gravity = {}) {
    if (p.size() != v.size() || p.empty() || p.size() > 1000000 || !(dt >= .00001f && dt <= .05f) ||
        iterations < 0 || iterations > 12)
      throw std::invalid_argument("fluid step");
    if (cached) {
      if (p.size() > 100000)
        throw std::invalid_argument("neighbor cache size");
      counts.resize(p.size());
      links.resize(p.size());
    }
    next.resize(p.size());
    predicted.resize(p.size());
    delta.resize(p.size());
    lambda.resize(p.size());
    for (size_t i = 0; i < p.size(); ++i) {
      V q = p[i] + (v[i] + gravity * dt) * dt;
      if (!std::isfinite(q.x + q.y + q.z))
        throw std::invalid_argument("fluid state");
      predicted[i] = clampTank(q);
    }
    float before = solve(iterations > 0);
    for (int k = 1; k < iterations; ++k)
      solve(true);
    float after = iterations ? solve(false) : before;
    for (size_t i = 0; i < p.size(); ++i)
      v[i] = (predicted[i] - p[i]) / dt;
    if (iterations) {
      // Symmetric XSPH smoothing uses the corrected positions from the last rebuild.
#ifdef _OPENMP
#pragma omp parallel for schedule(static) if (cached)
#endif
      for (int i = 0; i < int(p.size()); ++i) {
        V visc;
        reuse(i, [&](int j, float w, V) { visc += (v[j] - v[i]) * w; });
        delta[i] = visc * (.07f / rest);
      }
      for (size_t i = 0; i < p.size(); ++i)
        v[i] += delta[i];
    }
    p = predicted;
    return {before, after};
  }
};
} // namespace kilnray
