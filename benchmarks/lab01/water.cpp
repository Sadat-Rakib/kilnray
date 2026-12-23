#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>
#include <kilnray/fluid.hpp>
#include <kilnray/render.hpp>
using namespace kilnray;
using namespace std;
int main(int argc, char **argv) {
  const float dx = argc >= 4 ? stof(argv[3]) : .04f;
  if (!(dx >= .018f && dx <= .1f)) return 2;
  const int limit = int(ceil(.395f / dx));
  const int steps = argc >= 5 ? stoi(argv[4]) : 96;
  if (steps < 1 || steps > 2400) return 2;
  const int it = argc >= 2 ? stoi(argv[1]) : 3;
  const bool bounce = argc >= 6 && string(argv[5]) == "bounce";
  Fluid solver(dx, argc >= 3 && string(argv[2]) == "cache");
  vector<V> p, v;
  Stream seed{8147};
  for (int sign : {-1, 1})
    for (int i = -limit; i <= limit; i++)
      for (int j = -limit; j <= limit; j++)
        for (int k = -limit; k <= limit; k++) {
          V q = V(i, j, k) * dx;
          if (length(q) > .395f)
            continue;
          p.push_back(q + V(.485f * sign, .073f * sign, 0) + (seed.rnd() - .5f) * .0025f);
          v.push_back(V(-sign * 1.34f, .08f * sign, .024f * sign) + cross(V(.32, .57, .06), q));
        }
  cout << "step,count,ms,peakBefore,peakAfter,maxExtent,momentum\n";
  for (int step = 0; step < steps; step++) {
    auto start = chrono::steady_clock::now();
    vector<V> incoming;
    if (bounce) incoming = v;
    auto info = solver.step(p, v, steps == 96 ? 1.f / 120 : .8f / steps, it);
    if (bounce) {
      // Tank ablation only. Reflect outward velocity after projection onto the wall.
      auto contact = [](float x, float before, float &after) {
        if (abs(x) >= 1.04999f && x * before > 0)
          after = -.4f * before;
      };
      for (size_t i = 0; i < p.size(); ++i) {
        contact(p[i].x, incoming[i].x, v[i].x);
        contact(p[i].y, incoming[i].y, v[i].y);
        contact(p[i].z, incoming[i].z, v[i].z);
      }
    }
    auto ms = chrono::duration<double, milli>(chrono::steady_clock::now() - start).count();
    V sum;
    float extent = 0;
    for (size_t i = 0; i < p.size(); ++i) {
      auto q = p[i];
      sum += v[i];
      assert(isfinite(q.x + q.y + q.z));
      extent = max(extent, max(abs(q.x), max(abs(q.y), abs(q.z))));
    }
    assert(extent <= 1.051f);
    cout << step << ',' << p.size() << ',' << ms << ',' << info.before << ',' << info.after << ','
         << extent << ',' << length(sum) / p.size() << '\n';
    if (argc < 4 && step % 2 == 0) {
      ofstream file("out/water" + to_string(it) + "-" + to_string(step / 2) + ".pts", ios::binary);
      file.write(reinterpret_cast<char *>(p.data()), p.size() * sizeof(V));
      assert(file);
    }
  }
}
