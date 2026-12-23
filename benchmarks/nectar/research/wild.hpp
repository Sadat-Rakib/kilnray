#pragma once
#include "materials.hpp"
#include "second/relight.hpp"
namespace lab {
inline Finish wildBerry(const Vertex& v, Kind kind) {
  if (kind==Accent) return {V(.157,.043,.002)*(.65f+.55f*noise(v.local*97)),{},{1,.71,.21},.40,.36,.15};
  const auto cuticle=field(v.local*203), folds=field(v.local*43);
  const float speck=.96f+.23f*cuticle.value+.18f*folds.value+.12f*noise(v.local*12);
  return {V(.47,.00038,.0018)*speck, cuticle.grad*.015f+folds.grad*.022f,
          {1,.66,.57},.068f+.017f*cuticle.value,.57f,.29f,0,.085f};
}
// There is one surface normal and one tangent per filament, not three.
// Keep all three world-space positions (do not re-create them from edges:
// doing so would lose bit parity near silhouettes).
class StrandVertices {
  struct Strand { V position[3], normal, tangent; };
  static_assert(sizeof(Strand)==5*sizeof(V));
  std::vector<Strand> strands;
  size_t vertices = 0;
public:
  size_t size() const { return vertices; }
  void reserve(size_t count) { strands.reserve((count+2)/3); }
  void push_back(const Vertex &v) {
    size_t corner = vertices++ % 3;
    if (corner == 0) {
      strands.emplace_back();
      strands.back().normal = v.n;
      strands.back().tangent = v.local;
    }
    strands.back().position[corner] = v.p;
  }
  Vertex operator[](size_t index) const {
    const auto &f = strands[index/3];
    return {f.position[index%3],f.normal,f.tangent};
  }
};
struct WildStudio {
  const Mesh &mesh;
  Studio base;
  enum class Coat { Off, Legacy, Panels, Contact };
  Coat coating=Coat::Legacy;
#if defined(KILNRAY_GROW_VECTOR) || defined(KILNRAY_PLAIN_STRANDS)
  Mesh down;
#else
  IndexedGeometry<StrandVertices> down;
#endif
  // Tapered, double-sided triangular filaments grown in object coordinates.
  void grow(float angle) {
#ifndef KILNRAY_GROW_VECTOR
    // The first variate controls stochastic rounding. Summing candidates
    // bounds the final count before discarding inward-facing strands.
    size_t slots = 0;
    for(const auto &f:mesh.faces) {
      if (f.kind!=Gel) continue;
      const auto &a=mesh.points[f.a], &b=mesh.points[f.b], &c=mesh.points[f.c];
      Stream gen{hash32(grid(f.a,f.b,f.c))};
      const float area=.5f*length(cross(b.local-a.local,c.local-a.local));
      slots+=size_t(6100*area+gen.next());
    }
    down.points.reserve(3*slots);
    down.faces.reserve(slots);
#endif
    for(const auto& f:mesh.faces){
      if(f.kind!=Gel) continue;
      const auto &a=mesh.points[f.a], &b=mesh.points[f.b], &c=mesh.points[f.c];
      Stream gen{hash32(grid(f.a,f.b,f.c))};
      float area=.5f*length(cross(b.local-a.local,c.local-a.local));
      int count=int(6100*area+gen.next());
      for(int i=0;i<count;i++){
        float t=sqrtf(gen.next()), u=1-t, v=t*gen.next(), w=t-v;
        V root=a.local*u+b.local*v+c.local*w;
        V n=unit(a.attr*u+b.attr*v+c.attr*w);
        if(dot(n,root)<-.09f) continue;
        V r=perp(n);
        float phi=tau*gen.next();
        V axis=r*cosf(phi)+cross(n,r)*sinf(phi), side=cross(n,axis);
        float width=gen.between(.00029f,.00058f), len=gen.between(.0042f,.016f);
        V end=root+(axis+n*gen.between(.14f,.89f))*len;
        int index=down.points.size();
        for(auto q:{root-side*width,root+side*width,end})
          down.put({turn(q,angle),turn(n,angle),turn(axis,angle)});
        down.face(index,index+1,index+2,Solid);
      }
    }
    // The renderer builds the strand BVH after ingestion.
  }
  WildStudio(const Mesh& m,float angle,bool fibers=true):mesh(m),base(m,wildBerry){
    // The shared recipe below calls grow explicitly.
    base.ambient={.007,.002,.012};
    base.lights.emplace_back(V(-.33,2.37,3.3),V{},V(1),2.21,2.99,31,1.46,.06);
    base.lights.emplace_back(V(-1.4,2.68,-2.58),V{},V(1),3.4,1.75,14,.39,.12);
  }
  V skin(Ray ray,Hit hit,const Samples&s,V bg) const{
    if(hit.id<0){float h=ray.at(-ray.o.z/ray.d.z).y;return bg* (.90f-.10f*h) + V(.29,.39,.58)*ease(.1f,-1.f,h);}
    auto v=mesh.sample(hit);
    V c=coating==Coat::Contact
      ? base.traceFiltered(ray,hit,s,bg,[&](Ray r,float t){
           return down.trace<true>(r,visible,t).id>=0 ? .49f : 1.f;
        })
      : base.trace(ray,hit,s,bg);
    if(mesh.faces[hit.id].kind==Accent) return c + V(.003,.0007,.00008);
    const float up=ease(-.31f,.76f,v.p.y-.48f*v.p.x);
    const float fiber=sat(.56f+noise(v.local*289)*.95f+.39f*noise(v.local*413));
    const float rim=p5(1.f-.87f*sat(abs(dot(v.n,ray.d))));
    const float nv=sat(dot(v.n,unit(V(-.46,1,.26))));
    // Thin skin, warm diffuse return, irregular frost at grazing incidence.
    float silk=noise(v.local*V(111,410,349))+noise(v.local*V(390,170,257))*.64f;
    float tufts=ease(.52f,1.07f,silk+.28f*fiber);
    float fuzz=(.001f+1.02f*rim+.24f*tufts)*(.15f+.85f*nv)*fiber*(.003f+.91f*up*up);
    float edge=ease(.47f,.78f,abs(v.p.x-.06f));
    float back=.001f+.204f*up+.016f*nv+.37f*edge*(1-up);
    float rimFill=.0012f*ease(.47f,-.51f,v.p.y);
    float wax=.011f*up*up*(.23f+fiber)*(.11f+.89f*nv);
    return c*mix(V(.17,.22,.27),V(.52,.71,.62),up) +
      V(1,.002,.009)*back*(.24f+.76f*up)+V(1,.81,.75)*(fuzz+wax)+V(0,.23,1)*rimFill;
  }
  V trace(Ray ray,Hit hit,const Samples&s,V bg) const{
    V result=skin(ray,hit,s,bg);
    if(down.faces.empty() || coating==Coat::Off)return result;
    Hit h=down.trace(ray,visible,hit.t);
    if(h.id<0)return result;
    Vertex hair=down.sample(h);
    if(coating!=Coat::Legacy)
      return result*.75f+relight(base,mesh,down,hair,ray,s,coating==Coat::Contact);
    V light=unit(V(-.68,1.37,.37)-hair.p*.2f);
    float key=sat(.35f+.73f*dot(hair.n,light));
    if(mesh.trace<true>({hair.p+light*.0003f,light},visible,1.92f).id>=0) key*=.12f;
    float glint=powf(sat(1-sq(dot(unit(light-ray.d),hair.local))),10);
    float scatter=key*(.025f+.975f*ease(-.35f,.65f,hair.p.y-.48f*hair.p.x))*(.31f+1.08f*glint);
    return result*.75f+V(1,.88,.83)*scatter*1.02f;
  }
};
}
