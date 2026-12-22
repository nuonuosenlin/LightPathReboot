#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

enum class Material : int {
    Plain, Epoxy, Plaster, Coating, Aluminium, Steel, Copper,
    Polymer, Rubber, Cloth, Paper, Glazing, Laminate, Tread, Count
};

namespace materials {
// Layer order is shared with the surface shader. Periods are in metres.
// Albedo tint remains part-specific; emission and optical surfaces bypass this table.
struct Profile {
    float roughness, metallic, period, relief;
};
constexpr int count=int(Material::Count);
constexpr std::array<Profile,count> library{{
    {.60f,.00f,1.f,0},     // custom/default
    {.43f,.01f,1.82f,.09f}, // sealed floor
    {.80f,.00f,1.47f,.19f}, // fine plaster
    {.44f,.04f,.46f,.12f},  // powder coat
    {.29f,.82f,.39f,.16f},  // brushed aluminium
    {.36f,.77f,.52f,.17f},  // satin steel
    {.30f,.83f,.41f,.13f},  // copper and brass
    {.47f,.00f,.32f,.13f},  // moulded polymer
    {.82f,.00f,.22f,.21f},  // elastomer
    {.91f,.00f,.17f,.52f},  // woven upholstery
    {.88f,.00f,.24f,.18f},  // paper stock
    {.08f,.00f,1.6f,.00f}, // architectural glazing
    {.34f,.02f,.72f,.11f},  // laboratory worktop
    {.49f,.65f,.65f,.13f}   // anti-slip steel
}};

constexpr int resolution=256;
// Generate a repeatable, seamless micro-surface array once at startup.
// RG encodes slopes, B is local roughness variation, A is abrasion or dust.
inline std::vector<uint8_t> bake(){
    constexpr int N=resolution;
    std::vector<uint8_t> out(count*N*N*4);
    auto idx=[](int x,int y){return (y&(N-1))*N+(x&(N-1));};
    auto pack=[](float x){return uint8_t(255*std::clamp(x,0.f,1.f)+.5f);};
    std::vector<float> height(N*N),wear(N*N);
    uint32_t state=314159;
    auto random=[&](){state=1664525u*state+1013904223u;return (state>>8)/16777216.f;};
    for(int i=0;i<count;++i){
        auto mat=Material(i);
        std::fill(wear.begin(),wear.end(),0.f);
        for(int y=0;y<N;++y){
            float streak=random()-.5f;
            for(int x=0;x<N;++x){
                float a=random()-.5f;
                float h=.65f*a;
                if(mat==Material::Aluminium || mat==Material::Copper || mat==Material::Steel)
                    h=streak*(mat==Material::Steel?.62f:.95f)+.19f*a;
                if(mat==Material::Cloth){
                    float u=std::sin(.78539816f*x),v=std::sin(.78539816f*y);
                    h=.16f*a+.34f*(u*v+std::abs(u)-std::abs(v));
                }
                if(mat==Material::Paper) h=.32f*streak+.47f*a;
                if(mat==Material::Laminate || mat==Material::Epoxy)
                    wear[idx(x,y)]=a>.486f?random():0.f;
                if(mat==Material::Glazing) wear[idx(x,y)]=a>.494f?random():0.f;
                height[idx(x,y)]=h;
            }
        }
        if(mat==Material::Glazing){
            // A partial print, broken into arcs instead of a solid oval.
            for(int y=0;y<N;y++) for(int x=0;x<N;x++){
                float u=(x-134)/34.f,v=(y-117)/45.f;
                float r=std::hypot(u+.16f*v,v+.1f*u*u);
                float trace=std::max(0.f,std::sin(51.f*r+.7f*std::sin(6.f*u)));
                float mask=std::clamp(3.f*(1-r),0.f,1.f)*std::clamp(2.f*(.49f+u-v),0.f,1.f);
                wear[idx(x,y)]=std::max(wear[idx(x,y)],trace*mask*(.55f+.45f*random()));
            }
        }
        if(mat==Material::Epoxy || mat==Material::Coating || mat==Material::Steel ||
           mat==Material::Aluminium || mat==Material::Polymer || mat==Material::Copper){
            for(int j=0;j<34;++j){
                float x=N*random(),y=N*random(),angle=6.283185f*random();
                float dx=std::cos(angle),dy=std::sin(angle);
                int length=5+int(51*random());
                for(int k=0;k<length;++k){
                    int p=idx(int(x+dx*k),int(y+dy*k));
                    float w=std::sin(3.14159f*k/length)*(.38f+.54f*random());
                    wear[p]=std::max(wear[p],w);
                    height[p]-=.26f*w;
                }
            }
        }
        for(int y=0;y<N;++y) for(int x=0;x<N;++x){
            int k=idx(x,y),offset=4*(i*N*N+k);
            out[offset]=pack(.5f+.5f*(height[idx(x-1,y)]-height[idx(x+1,y)]));
            out[offset+1]=pack(.5f+.5f*(height[idx(x,y-1)]-height[idx(x,y+1)]));
            out[offset+2]=pack(.5f+height[k]);
            out[offset+3]=pack(wear[k]);
        }
    }
    return out;
}
}
