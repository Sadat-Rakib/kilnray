#include <cassert>
#include <cstring>
#include <limits>
#include <kilnray/fluid.hpp>
using namespace kilnray;
int main() {
  Fluid cached(.04f, true), direct(.04f);
  // More than forty neighbors triggers the overflow fallback.
  std::vector<V> p(64), v(64);
  for (int i = 0; i < 64; ++i)
    p[i] = V(i % 4, i / 4 % 4, i / 16) * .006f;
  auto q = p, w = v;
  for (int k = 0; k < 3; ++k) {
    cached.step(p, v, .005f, 3);
    direct.step(q, w, .005f, 3);
    assert(std::memcmp(p.data(), q.data(), p.size() * sizeof(V)) == 0);
  }
  p[0].x = std::numeric_limits<float>::quiet_NaN();
  try {
    cached.step(p, v, .005f, 3);
    return 1;
  } catch (const std::invalid_argument &) {
  }
}
