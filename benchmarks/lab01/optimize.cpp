#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <kilnray/sphere_depth.hpp>
using Clock = std::chrono::steady_clock;
using kilnray::Sphere;
int main() {
  std::vector<Sphere> balls;
  for (int i = 0; i < 89; ++i) {
    double r = (i % 7 + 8) * .011;
    balls.push_back(
        {((i * 131) % 97 - 48) / 71., ((i * 67) % 89 - 44) / 55., ((i * 37) % 53) / 71., r * r});
  }
  std::vector<double> a(384 * 384), b(a.size());
  for (int f = 0; f < 84; ++f) {
    auto brute = [&] {
      auto t = Clock::now();
      for (int j = 0; j < 384; j++)
        for (int i = 0; i < 384; i++) {
          double x = (i - 192 + f * .125) / 192., y = (j - 192) / 192., best = -1.;
          for (auto p : balls) {
            double dx = x - p.x, dy = y - p.y, d = p.r2 - dx * dx - dy * dy;
            if (d >= 0) {
              double z = p.z + std::sqrt(d);
              if (z > best)
                best = z;
            }
          }
          a[j * 384 + i] = best;
        }
      return std::chrono::duration<double, std::milli>(Clock::now() - t).count();
    };
    auto boxes = [&] {
      auto t = Clock::now();
      std::fill(b.begin(), b.end(), -1.);
      kilnray::sphereDepth(balls, b, 384, 384, f * .125);
      return std::chrono::duration<double, std::milli>(Clock::now() - t).count();
    };
    double t1, t2;
    if (f % 2) {
      t1 = brute();
      t2 = boxes();
    } else {
      t2 = boxes();
      t1 = brute();
    }
    assert(std::memcmp(a.data(), b.data(), a.size() * sizeof(double)) == 0);
    std::printf("%d,%.8f,%.8f\n", f, t1, t2);
  }
  bool rejected = false;
  try {
    kilnray::sphereDepth(balls, b, 0, 1);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  assert(rejected);
}
