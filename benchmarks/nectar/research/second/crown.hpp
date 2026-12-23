#pragma once
#include <kilnray/dispersion.hpp>
namespace lab {
using namespace kilnray;
// A deterministic dielectric tree for non-overlapping glass in air.
// Split both branches, use exact unpolarized Fresnel at each interface.
// Never normalize missing radiance back into the result.
struct Crown {
  // SCHOTT N-BK7, C / d / F. Three wavelength samples, not a spectral integrator.
  V index{1.51432f,1.51680f,1.52238f};
  V absorption{.14f,.08f,.045f}; // Artistic attenuation; not measured BK7 absorption.
  int limit=14;
  float cutoff=.00008f;
  struct Audit {
    int leaks=0, truncated=0;
    double leakEnergy=0, tail=0, absorbed=0;
  };
  template<class Env>
  V radiance(const Mesh& m,Ray r,Hit h,const Env& env,Audit* audit=nullptr) const{
    if(h.id<0)return {};
    float col[3]{};
    for(int c=0;c<3;++c) {
      struct Part {Ray ray;Hit hit;float weight;int bounce;bool inside;};
      Part stack[34];
      int size=1;
      stack[0]={r,h,1,0,false};
      while(size) {
        auto [ray,hit,w,bounces,inside]=stack[--size];
        if(inside) {
          const float pass=w*expf(-absorption[c]*hit.t);
          if(audit)audit->absorbed+=w-pass;
          w=pass;
        }
        V p=ray.at(hit.t),n=m.normal(hit);
        if(dot(ray.d,n)>0)n=-n;
        const float ratio=inside?index[c]:1.f/index[c];
        const V t=refract(ray.d,n,ratio);
        const float a=sat(-dot(ray.d,n)),b=sat(-dot(t,n));
        const bool tir=dot(t,t)<.5f;
        float f=1;
        if(!tir){
          const float s=(ratio*a-b)/max(.000001f,ratio*a+b);
          const float q=(ratio*b-a)/max(.000001f,ratio*b+a);
          f=sat(.5f*(s*s+q*q));
        }
        auto follow=[&](V d,bool interior,float importance) {
          if(importance<=0)return;
          if(importance<cutoff || bounces+1>min(limit,30)) {
            if(audit){audit->tail+=importance;audit->truncated++;}
            return;
          }
          d=unit(d);
          Ray next{p+d*(2*eps),d};
          Hit contact=m.trace(next);
          if(contact.id>=0)stack[size++]={next,contact,importance,bounces+1,interior};
          else if(!interior)col[c]+=importance*env(p,d,c);
          else if(audit){audit->leakEnergy+=importance;audit->leaks++;}
        };
        follow(reflect(ray.d,n),inside,w*f);
        if(!tir)follow(t,!inside,w*(1-f));
      }
    }
    return {col[0],col[1],col[2]};
  }
};
}
