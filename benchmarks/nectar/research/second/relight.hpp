#pragma once
#include <kilnray/studio.hpp>
namespace lab {
using namespace kilnray;
// Tapered strand: two-sided, longitudinal forward lobe and a broader back lobe.
// Reuse the same pair of sample dimensions as the skin for each softbox, so
// cast shadows and incident directions refer to the same emitter position.
template<class Coat> V relight(const Studio& studio, const Mesh& m, const Coat& coat,
  Vertex hair, Ray eye,const Samples& s,bool shadow){
  V out{};
  int dim=6;
  const V tangent=unit(hair.local);
  for(auto& box:studio.lights) {
    V delta=box.sample(s.at(dim),s.at(dim+1))-hair.p;
    dim+=2;
    const float dist=length(delta);
    if(dist<.001f)continue;
    const V light=delta/dist;
    const float power=box.power*sat(-dot(light,box.normal))/sq(dist);
    if(power<=0)continue;
    const Ray path={hair.p+light*.00021f,light};
    if(m.trace<true>(path,visible,dist).id>=0)continue;
    float visibility=1;
    if(shadow && coat.template trace<true>(path,visible,dist).id>=0)visibility=.49f;
    const float width=sqrtf(sat(1-sq(dot(light,tangent))));
    const float longitudinal=powf(sat(1-sq(dot(unit(light-eye.d),tangent))),11);
    const float trans=sq(sat(dot(light,eye.d)));
    const float overlap=sat(.5f+.5f*dot(light,hair.n));
    const float scatter=(.044f+.41f*longitudinal+.72f*trans)*width*(.15f+.85f*overlap);
    out+=box.rgb*V(1,.935,.84)*(power*scatter*visibility);
  }
  return out;
}
}
