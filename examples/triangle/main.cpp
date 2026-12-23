#include <kilnray/render.hpp>

using namespace kilnray;

Finish coral(const Vertex &, Kind) { return {{.85f, .11f, .06f}, {}}; }

int main() {
  Mesh mesh;
  int a = mesh.put({{-.8f, -.65f, 0}});
  int b = mesh.put({{.8f, -.65f, 0}});
  int c = mesh.put({{0, .75f, 0}});
  mesh.face(a, b, c, Solid);
  mesh.build();

  Studio studio(mesh, coral);
  studio.ambient = V(.7f);
  render(mesh, studio, {.04f, .05f, .08f}, 2.f, 256, 4, 2, "build/triangle.ppm");
}
