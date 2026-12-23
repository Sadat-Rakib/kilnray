#include <iostream>
#include "recipe.hpp"
#include "second/nectar.hpp"
#include <kilnray/render.hpp>
#include <chrono>
#include <memory>
#include <cstdint>
#include <cassert>
using namespace lab;
using Clock = std::chrono::steady_clock;
using std::string;
using std::vector;
struct Data {
  vector<V> p, n, tangent;
  vector<int> idx;
};
struct Model {
  Data d[3];
  vector<double> cells, styles;
  double pulp = 0, style = 0, fiber = 0;
};
V fv(botanical::D a) { return {float(a.x), float(a.y), float(a.z)}; }
double sec(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }
static void copy(botanical::Body &b, Data &d) {
  d.p.reserve(b.p.size());
  d.n.reserve(b.n.size());
  for (auto v : b.p)
    d.p.push_back(fv(v));
  for (auto v : b.n)
    d.n.push_back(fv(v));
  d.idx = std::move(b.idx);
}
static void append(Mesh &m, const Data &d, Kind kind) {
  int start = m.points.size();
  for (int i = 0; i < (int)d.p.size(); i++)
    m.put({d.p[i], d.n[i], d.p[i], d.n[i]});
  for (int j = 0; j < int(d.idx.size()); j += 3)
    m.face(start + d.idx[j], start + d.idx[j + 1], start + d.idx[j + 2], kind);
}
#define API extern "C" __attribute__((visibility("default")))
API Model *generate(double *times) {
  auto t = Clock::now();
  auto *g = new Model();
  botanical::Recipe r;
  botanical::Body b, s;
  for (auto &body : r.fruit) {
    body(b);
    g->cells.push_back(sec(t));
  }
  b.separate(r.centres);
  copy(b, g->d[0]);
  times[0] = sec(t);
  for (auto &style : r.styles) {
    style(s);
    g->styles.push_back(sec(t));
  }
  copy(s, g->d[1]);
  times[1] = sec(t);
  Mesh a;
  append(a, g->d[0], Gel);
  WildStudio rig(a, 0, false);
  rig.grow(0);
  auto &data = g->d[2];
  const auto &fur = rig.down;
  data.p.reserve(fur.points.size());
  data.n.reserve(fur.points.size());
  data.tangent.reserve(fur.faces.size());
  data.idx.reserve(fur.faces.size() * 3);
  for (auto f : fur.faces) {
    int first = data.p.size();
    for (int i : {f.a, f.b, f.c}) {
      auto v = fur.points[i];
      data.p.push_back(v.p);
      data.n.push_back(v.n);
    }
    data.tangent.push_back(fur.points[f.a].local);
    // Blender's surface normals need this winding. The native strand index order is restored on
    // input.
    data.idx.insert(data.idx.end(), {first, first + 2, first + 1});
  }
  times[2] = sec(t);
  return g;
}
API void release(Model *m) { delete m; }
API void *fieldData(Model *m, int k, int a) {
  auto &d = m->d[k];
  if (a == 0)
    return d.p.data();
  if (a == 1)
    return d.n.data();
  return d.idx.data();
}
API int count(Model *m, int k, int a) { return a == 0 ? m->d[k].p.size() : m->d[k].idx.size() / 3; }
API double tag(Model *m, int k, int i) { return k == 0 ? m->cells.at(i) : m->styles.at(i); }
struct Scene {
  Mesh mesh;
  std::unique_ptr<Nectar> studio;
};
API Scene *setup(Model *m, double *times) {
  auto t = Clock::now();
  auto *s = new Scene();
  auto &mesh = s->mesh;
  mesh.points.reserve(m->d[0].p.size() + m->d[1].p.size());
  mesh.faces.reserve((m->d[0].idx.size() + m->d[1].idx.size()) / 3);
  append(mesh, m->d[0], Gel);
  times[0] = sec(t);
  append(mesh, m->d[1], Accent);
  mesh.build();
  times[1] = sec(t);
  s->studio = std::make_unique<Nectar>(mesh, 0.f);
  s->studio->lens.aperture = .024f;
  auto &hairs = s->studio->lens.studio.down;
  auto &data = m->d[2];
  hairs.points.reserve(data.p.size());
  hairs.faces.reserve(data.p.size() / 3);
  for (int j = 0; j < int(data.p.size()); j += 3) {
    for (int i = j; i < j + 3; i++)
      hairs.put({data.p[i], data.n[i], data.tangent[j / 3]});
    hairs.face(j, j + 1, j + 2, Solid);
  }
  hairs.build();
  assert(mesh.faces.size() == 163346 && hairs.faces.size() == 147513);
  times[2] = sec(t);
  return s;
}
API void dispose(Scene *s) { delete s; }
API void renderRGB(Scene *s, int w, int spp, unsigned char *rgb, double *rows) {
  auto t = Clock::now();
  vector<V> linear(w * w);
  std::atomic<int> row = 0;
  auto work = [&]() {
    for (int y; (y = row++) < w;) {
      for (int x = 0; x < w; x++)
        linear[y * w + x] =
            samplePixel(s->mesh, *s->studio, {1.56, 1.18, 1.01}, w, 2.42f / w, x, y, spp);
      rows[y] = sec(t);
    }
  };
  std::vector<std::jthread> pool;
  for (int i = 0; i < 3; i++)
    pool.emplace_back(work);
  work();
  for (auto &p : pool)
    p.join();
  for (int i = 0; i < w * w; i++) {
    V v = linear[i];
    assert(std::isfinite(v.x + v.y + v.z));
    for (int k = 0; k < 3; k++)
      rgb[i * 3 + k] = printChannel(v[k]);
  }
}

#ifdef NECTAR_STILL
// Optional single-frame smoke test. No Blender process or benchmark timing.
int main() {
  constexpr int width = 1080;
  double stamps[3]{}, rows[width]{};
  auto *model = generate(stamps);
  auto *scene = setup(model, stamps);
  std::vector<unsigned char> rgb(width * width * 3);
  renderRGB(scene, width, 24, rgb.data(), rows);
  dispose(scene);
  release(model);
  std::cout << "P6\n" << width << " " << width << "\n255\n";
  std::cout.write(reinterpret_cast<const char *>(rgb.data()), rgb.size());
  return std::cout.flush() ? 0 : 1;
}
#endif
