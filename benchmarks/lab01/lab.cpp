#include "fibres.hpp"
#include <chrono>
#include <iostream>
#include <memory>
#include <kilnray/render.hpp>
using namespace kilnray;
using namespace std;
using namespace lab;
static_assert(sizeof(V) == 12);
template <class T> void readBlock(ifstream &in, T *data, size_t count) {
  if (!in.read(reinterpret_cast<char *>(data), count * sizeof(T)))
    throw runtime_error("truncated geometry");
}
Mesh load(const string &file, float angle) {
  Mesh mesh;
  ifstream in(file, ios::binary);
  while (in.peek() != EOF) {
    uint32_t hdr[3];
    readBlock(in, hdr, 3);
    auto [k, n, f] = hdr;
    if (k > 2 || n > 1000000 || f > 6000000 || f % 3)
      throw runtime_error("bad shape");
    vector<V> p(n), normal(n);
    vector<uint32_t> idx(f);
    readBlock(in, p.data(), n);
    readBlock(in, normal.data(), n);
    readBlock(in, idx.data(), f);
    int first = mesh.points.size();
    for (size_t j = 0; j < n; j++)
      mesh.put({turn(p[j], angle), turn(normal[j], angle), p[j], normal[j]});
    for (auto i : idx)
      if (i >= n)
        throw runtime_error("bad vertex");
    for (size_t j = 0; j < f; j += 3)
      mesh.face(first + idx[j], first + idx[j + 1], first + idx[j + 2],
                k == 0   ? Gel
                : k == 1 ? Accent
                         : Crystal);
  }
  mesh.build();
  return mesh;
}
void mist(const string &input, int w, const string &out) {
  ifstream in(input, ios::binary | ios::ate);
  auto size = in.tellg();
  if (size <= 0 || size > 120000000 || size % 12)
    throw runtime_error("bad point cloud");
  vector<V> pts(size / 12);
  in.seekg(0);
  readBlock(in, pts.data(), pts.size());
  // Orthographic depth shadows per directional light. No triangles per particle.
  const int res = 205;
  struct Light {
    V z, x, y;
    vector<float> depth;
    explicit Light(V dir) : z(unit(dir)), x(perp(z)), y(cross(z, x)), depth(res * res, -9) {}
    int project(V p) const {
      int i = clamp(int((dot(p, x) / spanY + .5f) * res), 1, res - 2);
      int j = clamp(int((dot(p, y) / spanY + .5f) * res), 1, res - 2);
      return i + j * res;
    }
    float shadow(V p) const {
      int k = project(p);
      float d = dot(p, z);
      float sum = 0;
      for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++)
          sum += ease(.14f, .003f, depth[k + i + j * res] - d);
      return sum / 9;
    }
  };
  Light key({-.9, 2.7, -.3}), rim({2, .9, 1});
  for (auto p : pts)
    for (auto l : {&key, &rim}) {
      auto &nearest = l->depth[l->project(p)];
      nearest = max(nearest, dot(p, l->z));
    }
  sort(pts.begin(), pts.end(), [](V a, V b) { return a.z < b.z; });
  vector<V> buf(w * w, V(.0014f));
  float radius = .00265f * w / spanY;
  for (auto p : pts) {
    float x = (.5f + p.x / spanY) * w, y = (.5f - p.y / spanY) * w;
    float light = .004f + (.58f * sq(key.shadow(p)) + .24f * sq(rim.shadow(p))) *
                              (.18f + .82f * ease(-.58f, .47f, p.y));
    for (int j = max(0, int(y - radius - 1)); j < min(w, int(y + radius + 1)); j++)
      for (int i = max(0, int(x - radius - 1)); i < min(w, int(x + radius + 1)); i++) {
        float d = sqrtf(sq(i + .5f - x) + sq(j + .5f - y));
        float a = sat(radius + .5f - d) * min(1.f, 2.f * radius);
        auto &pixel = buf[j * w + i];
        pixel = mix(pixel, V(light * (1.16f - .42f * d / (radius + .5f))), a);
      }
  }
  save(buf, w, w, out);
}
int main(int argc, char **argv) try {
  if (argc != 6 && argc != 9 && argc != 10)
    throw invalid_argument("lab WIDTH SPP FRAMES THREADS MASK [FILE LOOK ANGLE [turn|rebuild]]");
  string look = argc >= 9 ? argv[7] : "studio";
  int w = stoi(argv[1]), spp = stoi(argv[2]), frames = stoi(argv[3]), workers = stoi(argv[4]),
      mask = stoi(argv[5]);
  if (w < 64 || w > 4096 || frames < 1 || frames > 600 || mask < 1 || mask > 15 || spp < 1 ||
      spp > 4096 || workers < 1 || workers > 128)
    throw invalid_argument("dimensions");
  const bool sequence = argc == 10;
  const bool reuse = sequence && string(argv[9]) == "turn";
  if (sequence && ((!reuse && string(argv[9]) != "rebuild") || (mask != 1 && mask != 2)))
    throw invalid_argument("turntable mode");
  unique_ptr<Mesh> rest;
  unique_ptr<Fibres> fibres;
  for (int id = 0; id < 4; id++)
    if (mask & (1 << id))
      for (int f = 0; f < frames; f++) {
        string out = "out/p" + to_string(id) + "-" + to_string(f) + ".ppm";
        int strands = 0;
        size_t coatTriangles = 0;
        auto start = chrono::steady_clock::now(), built = start;
        if (id >= 2)
          mist(argc >= 9 ? argv[6] : "out/" + to_string(id) + "-" + to_string(f) + ".pts", w, out);
        else {
          float angle = argc >= 9 ? stof(argv[8]) : (id == 0 ? .8f : .55f) * f / max(1, frames - 1);
          if (sequence)
            angle *= float(f) / max(1, frames - 1);
          Mesh m = load(argc >= 9 ? argv[6] : "out/" + to_string(id) + ".mesh", angle);
          built = chrono::steady_clock::now();
          if (id == 0 && look == "velvet") {
            if (sequence && !rest)
              rest = make_unique<Mesh>(load(argv[6], 0));
            if (!reuse)
              fibres.reset();
            if (!fibres)
              fibres = make_unique<Fibres>(sequence ? *rest : m, sequence ? 0 : angle);
            VelvetStudio studio(m, *fibres, sequence ? angle : 0);
            strands = fibres->strands;
            coatTriangles = fibres->coat.faces.size();
            built = chrono::steady_clock::now();
            renderWith(m, studio, {1.56, 1.18, 1.01}, spanY, w, spp, workers, out);
          } else if (id == 0 && look == "macro") {
            MacroStudio studio(m);
            renderWith(m, studio, {1.56, 1.18, 1.01}, spanY, w, spp, workers, out);
          } else if (id == 0) {
            Studio s = fruitStudio(m, look == "smooth", look == "front");
            render(m, s, {1.56, 1.18, 1.01}, spanY, w, spp, workers, out);
          } else {
            GlassStudio studio(m, look == "strip");
            if (look == "clear")
              studio.glass.index = V(1.52f);
            renderWith(m, studio, V(.001), spanY, w, spp, workers, out);
          }
        }
        auto ms = [](auto dt) { return chrono::duration<double, milli>(dt).count(); };
        cout << id << ',' << f << ',' << ms(built - start) << ','
             << ms(chrono::steady_clock::now() - built);
        if (strands)
          cout << ',' << strands << ',' << coatTriangles;
        cout << endl;
      }
} catch (const exception &e) {
  cerr << e.what() << endl;
  return 1;
}
