#pragma once
#include <kilnray/mesh.hpp>
#include <fstream>
#include <string>

// Local interchange with export.js: native uint32 and float32, one block per mesh.
inline void loadFruit(kilnray::Mesh &scene, const std::string &path) {
  using namespace kilnray;
  static_assert(sizeof(V) == 12 && sizeof(float) == 4);
  std::ifstream in(path, std::ios::binary);
  if (!in)
    throw std::runtime_error("cannot open " + path + "; run make meshes");
  auto read = [&](auto &x) {
    if (!in.read(reinterpret_cast<char *>(&x), sizeof x))
      throw std::runtime_error("truncated geometry");
  };
  while (in.peek() != EOF) {
    uint32_t n, count, k;
    read(n);
    read(count);
    read(k);
    if (!n || scene.points.size() + n > 1000000 || count % 3 || count > 6000000 || k > 3)
      throw std::runtime_error("invalid mesh header");
    int base = int(scene.points.size());
    for (unsigned i = 0; i < n; ++i) {
      V p;
      read(p);
      p = p / 250.f;
      scene.put({p, {}, p, {3, 0, 0}});
    }
    for (unsigned i = 0; i < n; ++i)
      read(scene.points[base + i].n);
    Kind kind = k == 0 ? Gel : k == 1 ? Accent : Solid;
    for (unsigned i = 0; i < count; i += 3) {
      uint32_t a, b, c;
      read(a);
      read(b);
      read(c);
      if (a >= n || b >= n || c >= n)
        throw std::runtime_error("invalid triangle");
      scene.face(base + a, base + b, base + c, kind);
    }
    if (k == 2)
      for (unsigned i = 0; i < n; ++i)
        read(scene.points[base + i].attr);
  }
}
