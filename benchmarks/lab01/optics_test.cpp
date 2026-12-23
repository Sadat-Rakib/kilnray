#include <cassert>
#include <iostream>
#include <kilnray/dispersion.hpp>
using namespace kilnray;
int main() {
  Mesh m;
  for (int i = 0; i < 2; i++) {
    V n(0, 0, i ? -1 : 1);
    float z = i ? -.2f : 0;
    int base = m.put({{-1, -1, z}, n});
    m.put({{1, -1, z}, n});
    m.put({{0, 1, z}, n});
    m.face(base, base + 1, base + 2, Crystal);
  }
  m.build();
  OpticalGlass g;
  Ray ray{{0, 0, 1}, {0, 0, -1}};
  auto h = m.trace(ray);
  auto uniform = [](V, V, int) { return 1.f; };
  auto c = g.radiance(m, ray, h, uniform);
  for (int i = 0; i < 3; i++) {
    float f = sq((g.index[i] - 1) / (g.index[i] + 1));
    float expected = f + sq(1 - f) * expf(-.2f * g.absorption[i]);
    assert(abs(c[i] - expected) < 1.e-4f);
  }
  auto dark = g.radiance(m, ray, Hit{}, uniform);
  assert(length(dark) == 0);
  auto tir = refract(unit(V(.9f, 0, .1f)), {0, 0, -1}, 1.52f);
  assert(length(tir) == 0);
  std::cout << "PASS slab RGB Fresnel + absorption, total reflection, miss\n";
}
