#include "scene.hpp"
#include <glm/trigonometric.hpp>
#include <glm/geometric.hpp>
#include <algorithm>
#include <cmath>

namespace {
using glm::vec3;
constexpr vec3 ink(.027f,.042f,.065f), steel(.31f,.38f,.45f), paper(.84f,.83f,.73f);
constexpr vec3 enamel(.65f,.74f,.78f), brass(.77f,.37f,.09f), rubber(.017f,.022f,.03f);
constexpr vec3 amber(1,.49f,.075f), cyan(.16f,.8f,1), white(.87f,.95f,1);
constexpr float pi=3.14159265f;

constexpr vec3 copper(.67f,.244f,.078f);
Material finish(vec3 tint){
    if(tint==steel) return Material::Steel;
    if(tint==brass || tint==copper) return Material::Copper;
    if(tint==rubber) return Material::Rubber;
    if(tint==ink) return Material::Polymer;
    if(tint==paper) return Material::Paper;
    return Material::Coating;
}
struct Fitout {
    Scene& s;
    Box& part(vec3 p,vec3 size,vec3 color,float light=0,float yaw=0){
        s.details.push_back({p,size,color,yaw,light});
        auto& b=s.details.back();
        b.material=finish(color);
        b.roughness=.55f;
        if(color==steel || color==brass){b.metalness=.76f;b.roughness=.36f;}
        if(color==rubber || color==paper) b.roughness=.89f;
        return b;
    }
    Box& solid(vec3 p,vec3 size,vec3 color){
        s.boxes.push_back({p,size,color});
        s.boxes.back().material=finish(color);
        s.boxes.back().bevel=true;
        return s.boxes.back();
    }
    Box& tube(vec3 p,float d,float length,vec3 color,Axis axis=Axis::Y,float glow=0){
        auto& b=part(p,{d,length,d},color,glow);
        if(color==steel) b.material=Material::Aluminium;
        b.axis=axis;
        b.mesh=Mesh::Cylinder;
        return b;
    }
    void hoop(vec3 p,float diameter,float depth,vec3 color,float glow=0,bool thin=false){
        tube(p,diameter,depth,color,Axis::Y,glow).mesh=thin?Mesh::ThinRing:Mesh::Ring;
    }
    void screen(vec3 p,float w,vec3 accent,int seed){
        float h=w*.57f;
        solid(p,{w,h,.095f},ink);
        part(p+vec3(0,0,.052f),{w*.95f,h*.89f,.016f},{.012f,.055f,.086f},.32f);
        for(int i=0;i<4;++i)
            part(p+vec3(0,h*(i*.19f-.32f),.063f),{w*.88f,.006f,.004f},steel,.12f);
        for(int i=0;i<24;++i){
            float u=(i+.5f)/24;
            float a=std::sin(u*13+seed);
            float v=(.14f+.56f*a*a*std::exp(-5*(u-.53f)*(u-.53f)))*h;
            part(p+vec3((u-.5f)*w*.84f,v*.5f-h*.33f,.072f),{w*.022f,v,.012f},
                 seed?lab::spectralColor(416+u*248):accent,.93f);
        }
        for(int j=0;j<3;++j)
            part(p+vec3(w*(.26f+.06f*j),-h*.465f,.058f),{w*.035f,.01f,.01f},accent,.87f);
    }
    void notebook(vec3 p){
        // Position paper, binding and writing in the same local frame.
        constexpr float yaw=-.18f;
        auto at=[&](float x,float y,float z){
            return p+vec3(x*std::cos(yaw)+z*std::sin(yaw),y,z*std::cos(yaw)-x*std::sin(yaw));
        };
        part(p,{.46f,.024f,.35f},ink,0,yaw).bevel=true;
        part(at(.006f,.020f,0),{.431f,.016f,.331f},paper,0,yaw);
        part(at(-.199f,.029f,0),{.017f,.003f,.332f},brass,0,yaw);
        part(at(.104f,.027f,-.169f),{.047f,.002f,.031f},amber,0,yaw);
        part(at(-.082f,.029f,-.118f),{.145f,.001f,.011f},ink,0,yaw);
        for(int i=0;i<8;++i){
            float z=-.08f+i*.026f;
            float w=.118f+.019f*((i*3)%5);
            part(at(-.155f+w*.5f,.029f,z),{w,.001f,.003f},steel,0,yaw);
            if(i%3!=2) part(at(.095f,.029f,z),{.046f,.001f,.003f},steel,0,yaw);
        }
        for(int i=0;i<6;++i)
            part(at(-.21f,.028f,i*.052f-.13f),{.043f,.007f,.006f},steel,0,yaw);
        auto pen=[&](float z,float diameter,float length,vec3 finish){
            tube(at(.164f,.037f,z),diameter,length,finish,Axis::Z).yaw=yaw;
        };
        pen(.009f,.018f,.177f,brass);
        pen(-.109f,.020f,.059f,ink);
        pen(-.078f,.021f,.005f,steel);
        pen(.111f,.012f,.027f,steel);
        pen(.128f,.004f,.007f,ink);
        part(at(.164f,.048f,-.096f),{.005f,.004f,.071f},steel,0,yaw);
    }
    void cabinet(vec3 p,float width,float height,float depth,int drawers){
        // Visible carcass sits inside the existing solid picking and collision envelope.
        const float face=p.z+depth*.5f;
        part({p.x,p.y+.065f,p.z},{width-.18f,.13f,depth-.12f},ink);
        for(float sign:{-1.f,1.f})
            part({p.x+sign*(width*.5f-.025f),p.y+height*.54f,p.z},{.05f,height-.13f,depth},enamel).bevel=true;
        part({p.x,p.y+height*.52f,p.z-depth*.5f+.025f},{width-.10f,height-.14f,.05f},enamel);
        const float bay=(width-.14f)/drawers;
        for(int i=0;i<drawers;++i){
            float x=p.x+(i+.5f-drawers*.5f)*bay;
            // A recessed dark liner remains visible through the drawer gaps.
            part({x,p.y+height*.54f,face-.044f},{bay-.006f,height-.16f,.018f},ink);
            const float bottom=p.y+.14f, step=(height-.16f)/3;
            for(int j=0;j<3;++j){
                float y=bottom+(j+.5f)*step;
                part({x,y,face-.016f},{bay-.023f,step-.012f,.045f},steel).bevel=true;
                for(float side:{-1.f,1.f})
                    part({x+side*.122f,y,face+.024f},{.025f,.025f,.036f},ink);
                part({x,y,face+.048f},{.278f,.021f,.019f},ink).bevel=true;
                part({x+bay*.32f,y,face+.009f},{.087f,.043f,.006f},ink);
                part({x+bay*.32f,y,face+.013f},{.078f,.033f,.003f},paper);
            }
        }
    }
    void cable(vec3 a,vec3 b,float diameter=.024f){
        // The supplied segments are horizontal or vertical.
        vec3 delta=b-a;
        float length=std::sqrt(glm::dot(delta,delta));
        if(length<.001f) return;
        auto& segment=tube((a+b)*.5f,diameter,length,rubber,
                           std::abs(delta.y)>.001f?Axis::Y:Axis::Z);
        if(segment.axis==Axis::Z) segment.yaw=std::atan2(delta.x,delta.z);
        part(b,vec3(diameter),rubber).mesh=Mesh::Sphere;
    }
    void opticalRail(vec3 p,float length){
        part(p,{length,.062f,.34f},steel).bevel=true;
        for(float z:{-.118f,.118f}){
            part(p+vec3(0,.035f,z),{length-.03f,.012f,.028f},ink);
            for(int i=0;i<int(length/.10f);++i){
                float x=-length*.5f+.065f+i*.10f;
                tube(p+vec3(x,.035f,z),.022f,.008f,ink);
            }
        }
        for(float side:{-1.f,1.f})
            part(p+vec3(side*(length*.5f-.03f),-.032f,0),{.06f,.07f,.36f},rubber);
    }
    void chair(vec3 p){
        auto& body=solid(p+vec3(0,.35f,0),{.64f,.7f,.62f},ink);
        body.mesh=Mesh::Hidden;
        tube(p+vec3(0,.24f,0),.12f,.32f,ink);
        tube(p+vec3(0,.40f,0),.073f,.23f,steel);
        tube(p+vec3(0,.455f,0),.22f,.065f,ink);
        part(p+vec3(.13f,.455f,-.12f),{.28f,.028f,.035f},steel);
        for(int j=0;j<5;++j){
            float a=j*2*pi/5;
            vec3 r(std::sin(a),0,std::cos(a));
            part(p+.17f*r+vec3(0,.11f,0),{.061f,.055f,.35f},steel,0,a);
            tube(p+.30f*r+vec3(0,.093f,0),.051f,.11f,steel);
            for(float side:{-1.f,1.f}){
                vec3 tangent(std::cos(a),0,-std::sin(a));
                auto& wheel=tube(p+.30f*r+side*.038f*tangent+vec3(0,.059f,0),.112f,.035f,rubber,Axis::X);
                wheel.yaw=a;
            }
        }
        auto& seat=part(p+vec3(0,.52f,0),{.63f,.13f,.56f},rubber);
        seat.mesh=Mesh::Sphere;
        seat.material=Material::Cloth;
        solid(p+vec3(0,.89f,.28f),{.56f,.73f,.12f},ink).mesh=Mesh::Hidden;
        part(p+vec3(0,.89f,.28f),{.56f,.73f,.13f},ink).mesh=Mesh::Sphere;
        part(p+vec3(0,.71f,.254f),{.16f,.41f,.07f},ink).bevel=true;
        auto& pad=part(p+vec3(0,.89f,.346f),{.42f,.50f,.025f},rubber);
        pad.mesh=Mesh::Sphere;
        pad.size={.49f,.62f,.072f};
        part(p+vec3(0,.89f,.216f),{.49f,.62f,.072f},rubber).mesh=Mesh::Sphere;
        pad.material=Material::Cloth;
        for(float side:{-1.f,1.f}){
            part(p+vec3(side*.30f,.64f,0),{.04f,.29f,.044f},steel);
            part(p+vec3(side*.30f,.79f,0),{.072f,.041f,.28f},ink);
        }
    }
    void stripes(vec3 p,float w){
        part(p,{w,.009f,.23f},ink);
        for(int j=0;j<int(w/.22f);++j)
            part(p+vec3(-w*.5f+.12f+.22f*j,.007f,0),{.095f,.008f,.204f},amber,.28f,-.43f);
    }
    void warning(vec3 p){
        // Black and amber laser warning plate with a radial burst.
        part(p,{.45f,.42f,.034f},ink);
        part(p+vec3(0,0,.022f),{.404f,.37f,.017f},amber,.41f);
        part(p+vec3(-.065f,0,.034f),{.22f,.024f,.009f},rubber);
        for(int j=-3;j<=3;++j)
            part(p+vec3(.062f,j*.036f,.036f),{.018f*(7-std::abs(j)*2),.025f,.009f},rubber);
    }
    void portal(float x,float z,vec3 tint){
        for(float side:{-1.f,1.f}){
            part({x+side*1.39f,1.5f,z},{.095f,3,.17f},steel);
            for(int i=0;i<5;++i)
                part({x+side*1.33f,.31f+.134f*i,z},{.035f,.072f,.18f},tint,.62f);
            tube({x+side*1.21f,2.95f,z},.085f,1.79f,brass,Axis::Z);
        }
        part({x,3.02f,z},{2.84f,.17f,.18f},ink);
        part({x,2.925f,z},{1.63f,.023f,.13f},tint,1.5f);
        stripes({x,.012f,z},2.67f);
    }
};
}

void lab::furnishLab(Scene& s)
{
    Fitout d{s};
    // The original low cabinets now support the optical rail and a workstation.
    d.solid({-5.15f,.88f,-5},{3.37f,.10f,1.19f},paper).material=Material::Laminate;
    d.tube({-5.79f,1.17f,-5.26f},.073f,.57f,steel);
    d.screen({-5.79f,1.58f,-5.24f},1.28f,cyan,0);
    d.part({-5.79f,.959f,-4.72f},{.67f,.046f,.23f},ink).bevel=true;
    for(int i=0;i<4;++i)
        d.part({-5.79f,.985f,-4.794f+i*.049f},{.57f,.01f,.021f},steel);
    d.notebook({-5.05f,.944f,-4.72f});
    d.chair({-5.55f,0,-3.79f});
    d.solid({-4.29f,1.f,-5.15f},{1.19f,.134f,.37f},ink).mesh=Mesh::Hidden;
    d.opticalRail({-4.29f,1.03f,-5.15f},1.19f);
    for(int i=0;i<3;++i){
        vec3 p(-4.72f+.42f*i,1.42f,-5.15f);
        d.tube(p-vec3(0,.22f,0),.042f,.35f,steel);
        d.tube(p,.38f,.062f,brass,Axis::X).mesh=Mesh::Ring;
        d.tube(p,.306f,.02f,cyan,Axis::X,.1f).opacity=.27f;
    }
    d.warning({1.19f,1.51f,-8.13f});
    d.screen({5.6f,1.36f,-5.23f},1.03f,amber,0);
    d.part({5.6f,1.f,-5.25f},{.13f,.37f,.09f},steel);
    d.notebook({5.58f,.852f,-4.74f});
    d.chair({5.87f,0,-3.87f});
    // Bench visible in the foreground from the entry.
    d.solid({-3.96f,.42f,3.82f},{3.18f,.84f,1.08f},ink).mesh=Mesh::Hidden;
    d.cabinet({-3.96f,0,3.82f},3.18f,.84f,1.08f,3);
    d.solid({-3.96f,.883f,3.82f},{3.31f,.086f,1.18f},paper).material=Material::Laminate;

    d.notebook({-3.12f,.94f,4.07f});
    d.solid({-4.55f,1.14f,3.79f},{1.14f,.43f,.58f},enamel).mesh=Mesh::Hidden;
    d.part({-4.55f,1.14f,3.79f},{1.14f,.43f,.58f},enamel).bevel=true;
    d.part({-4.55f,1.14f,4.084f},{1.10f,.375f,.025f},ink).bevel=true;
    d.part({-4.30f,1.24f,4.102f},{.31f,.098f,.018f},{.026f,.12f,.16f},.18f);
    for(int i=0;i<7;++i)
        d.part({-4.415f+i*.038f,1.235f,4.114f},{.016f,.035f+.006f*(i%3),.008f},cyan,.68f);
    for(float x:{-5.06f,-4.04f}) for(float y:{.98f,1.30f})
        d.tube({x,y,4.104f},.023f,.018f,steel,Axis::Z);
    for(int i=0;i<6;++i)
        d.part({-4.547f,1.359f,3.63f+i*.055f},{.68f,.013f,.022f},ink);
    for(float x:{-4.92f,-4.18f})
        d.part({x,.936f,3.79f},{.14f,.033f,.39f},rubber).bevel=true;
    d.tube({-4.67f,1.15f,4.1f},.30f,.12f,ink,Axis::Z);
    d.tube({-4.67f,1.15f,4.17f},.218f,.026f,cyan,Axis::Z,.32f);
    for(int j=0;j<3;++j){
        float x=-4.32f+j*.098f;
        d.tube({x,1.13f,4.102f},.081f,.012f,steel,Axis::Z);
        d.tube({x,1.13f,4.123f},.059f,.034f,brass,Axis::Z);
        d.tube({x,1.13f,4.141f},.047f,.004f,ink,Axis::Z);
        d.part({x,1.145f,4.144f},{.004f,.016f,.002f},paper);
    }
    d.tube({-4.07f,1.08f,3.477f},.055f,.043f,steel,Axis::Z);
    d.cable({-4.07f,1.08f,3.455f},{-4.07f,.954f,3.455f});
    d.cable({-4.07f,.954f,3.455f},{-3.06f,.954f,3.29f});
    d.cable({-3.06f,.954f,3.29f},{-3.06f,.954f,3.237f});
    d.cable({-3.06f,.954f,3.237f},{-3.06f,.20f,3.237f});
    d.part({-3.06f,.20f,3.24f},{.11f,.09f,.042f},ink).bevel=true;
    d.tube({-5.10f,1.31f,3.47f},.041f,.81f,steel);
    d.part({-4.61f,1.74f,3.47f},{1.05f,.09f,.13f},steel);
    d.part({-4.61f,1.68f,3.47f},{.94f,.024f,.11f},paper,1.55f);
    d.chair({-3.61f,0,4.94f});
    for(int i=0;i<4;++i)
        d.part({-1.34f+(i%2)*.39f,2.26f+(i/2)*.56f,-7.927f},{.32f,.44f,.017f},i==1?brass:paper);
}

void lab::furnishAnalysis(Scene& s)
{
    Fitout d{s};
    for(float sign:{-1.f,1.f}){
        for(int k=0;k<2;++k)
            d.tube({exitX+sign*(1.32f+.145f*k),.37f,-14.65f},.072f,11.85f,k?steel:brass,Axis::Z);
        for(int j=0;j<6;++j)
            d.part({exitX+sign*1.405f,.35f,-9.6f-2*j},{.36f,.23f,.10f},ink);
    }
    d.warning({3.60f,1.64f,-33.31f});
    d.portal(finalExitX,-34.69f,cyan);
    // Recessed instrument cabinets, sample cassette library and spectral readouts.
    for(int k=0;k<3;++k){
        float x=-2.95f+2.48f*k;
        d.solid({x,.55f,-31.97f},{2.38f,1.1f,1.09f},enamel).mesh=Mesh::Hidden;
        d.cabinet({x,0,-31.97f},2.38f,1.1f,1.09f,3);
        d.solid({x,1.16f,-31.97f},{2.43f,.12f,1.2f},steel).material=Material::Laminate;

        d.solid({x,2.38f,-32.8f},{2.38f,2.76f,.26f},enamel);
        d.screen({x,2.73f,-32.56f},2.08f,cyan,k+1);
        for(float side:{-1.f,1.f}){
            d.cable({x+side*.92f,2.15f,-32.49f},{x+side*.92f,1.23f,-32.49f},.018f);
            d.part({x+side*.92f,1.83f,-32.47f},{.04f,.075f,.038f},steel);
        }
        d.part({x,3.57f,-32.59f},{2.21f,.09f,.13f},white,1.45f);
        for(int i=0;i<5;++i){
            float px=x+(i-2)*.39f;
            d.solid({px,1.52f,-32.14f},{.33f,.60f,.45f},ink);
            for(float side:{-1.f,1.f}){
                d.part({px+side*.147f,1.52f,-31.896f},{.022f,.53f,.036f},steel);
                d.tube({px+side*.128f,1.79f,-31.89f},.022f,.017f,steel,Axis::Z);
            }
            d.part({px,1.305f,-31.901f},{.18f,.035f,.012f},paper);
            d.part({px,1.56f,-31.90f},{.255f,.41f,.04f},plates[i].pass,.66f);
            d.part({px,1.86f,-32.14f},{.19f,.083f,.11f},steel);
        }
    }
    d.notebook({1.78f,1.24f,-31.58f});
    d.chair({-1.4f,0,-30.43f});
    for(float x:{-2.45f,2.56f,7.75f}){
        for(int j=0;j<3;++j){
            float z=-22.82f-j*4.08f;
            d.part({x,4.36f,z},{2.25f,.15f,1.47f},enamel).bevel=true;
            d.part({x,4.269f,z},{2.07f,.025f,1.29f},white,1.32f);
            for(int k=-2;k<=2;++k)
                d.part({x+.39f*k,4.24f,z},{.027f,.033f,1.32f},steel);
        }
    }
    for(int i=0;i<6;++i){
        float z=-22.24f-i*1.93f;
        d.solid({10.74f,2.06f,z},{.14f,3.58f,1.81f},enamel);
        d.part({10.658f,2.05f,z},{.035f,2.8f,1.42f},ink);
        for(int j=0;j<5;++j)
            d.part({10.625f,1.0f+.51f*j,z},{.034f,.31f,1.29f},plates[j].pass,.39f);
    }
    s.spotLights.push_back({{{-.36f,4.13f,-30.48f},white,62,9},{-.5f,1.1f,-32.55f},.58f,1.04f});
}

void lab::darkroom(Scene& s)
{
    Fitout d{s};
    d.warning({-.99f,1.52f,-51.077f});
    d.portal(prismExitX,-52.42f,amber);
    d.solid({-4.46f,2.65f,-43.5f},{.48f,5.3f,15.45f},ink).mesh=Mesh::Hidden;
    for(int i=0;i<36;++i){
        float z=-36.13f-i*.421f;
        d.part({-4.48f,2.66f,z},{.44f,4.58f,.25f},rubber,0,.51f);
        if(i%6==2) d.part({-4.236f,1.18f,z},{.04f,.082f,.18f},amber,.78f);
    }
    for(int j=0;j<6;++j){
        float z=-37.1f-2.52f*j;
        d.part({-4.18f,3.66f,z},{.09f,.034f,1.61f},cyan,.36f);
        d.part({-4.18f,1.9f,z},{.078f,3.46f,.075f},steel);
    }
    for(int i=0;i<8;++i){
        float x=2.85f+1.08f*i;
        d.part({x,1.46f,-50.88f},{.96f,2.f,.10f},rubber);
        for(int j=0;j<6;++j)
            d.part({x,.69f+j*.29f,-50.79f},{.85f,.095f,.085f},ink);
    }
    for(float x:{-3.6f,9.82f}){
        d.part({x,.045f,-43.44f},{.17f,.085f,14.9f},rubber);
        for(int i=0;i<18;++i)
            d.part({x,.093f,-36.6f-i*.8f},{.035f,.014f,.34f},amber,.56f);
    }
    for(vec3 p:{vec3(0,4.74f,-40.8f),vec3(6.36f,4.74f,-47.48f)}){
        d.tube(p,.77f,.36f,ink);
        d.hoop(p-vec3(0,.192f,0),.66f,.029f,cyan,.76f);
        s.spotLights.push_back({{p-vec3(0,.23f,0),cyan,27,6.5f},p+vec3(.13f,-4,0),.29f,.58f});
    }
}

void lab::reactorHall(Scene& s,float on)
{
    Fitout d{s};
    const vec3 O(reactor.x,0,reactor.z),up(0,1,0);

    const float power=.23f+.61f*on;
    d.warning({-.52f,1.6f,-64.36f});
    // Cable bundles in recessed floor channels between the emitter and power bus.
    for(float side:{-1.f,1.f}){
        for(int j=0;j<3;++j){
            float x=O.x+side*(6.37f+.10f*j);
            d.tube({x,.031f,-61.99f},.056f,11.93f,j==1?copper:rubber,Axis::Z);
            for(int k=0;k<7;++k)
                d.tube({x,.036f,-56.4f-1.83f*k},.073f,.12f,steel,Axis::Z);
        }
        for(int i=0;i<5;++i){
            float z=-56.41f-2.63f*i;
            vec3 base(O.x+side*7.46f,0,z);
            d.part(base+up*2.42f,{.22f,3.46f,2.16f},ink);
            for(int j=0;j<7;++j)
                d.part(base+vec3(-side*.14f,1.03f+.268f*j,0),{.097f,.104f,1.84f},steel);
            d.part(base+vec3(-side*.12f,3.55f,0),{.19f,.37f,1.81f},copper);
        }
    }
    // Inspection pit: a glass deck covers the well, beneath the optical plane.
    d.part(O-4.23f*up,{4.2f,.12f,4.2f},rubber);
    d.tube(O-2.1f*up,1.39f,4.22f,steel);
    for(int i=0;i<6;++i){
        vec3 p=O-up*(.31f+i*.66f);
        d.hoop(p,3.76f,.129f,steel);
        d.hoop(p-.10f*up,3.34f,.047f,cyan,power,true);
        d.tube(p,1.68f,.145f,brass);
        d.tube(p+.101f*up,1.51f,.049f,cyan,Axis::Y,power);
    }
    for(float sign:{-1.f,1.f}){
        d.part(O+vec3(2*sign,-2,0),{.09f,4.18f,4},ink);
        d.part(O+vec3(0,-2,2*sign),{4,4.18f,.09f},ink);
        d.part(O+vec3(1.98f*sign,.009f,0),{.085f,.022f,4.05f},brass);
        d.part(O+vec3(0,.009f,1.98f*sign),{4.05f,.022f,.085f},brass);
    }
    for(int i=0;i<12;++i){
        float a=i*pi/6;
        vec3 radial(std::sin(a),0,std::cos(a));
        d.part(O+1.45f*radial+up*.005f,{.047f,.028f,1.06f},steel,0,a);
        d.tube(O+1.84f*radial-2.f*up,.13f,4,ink);
    }
    // Upper maintenance ring with four bridges and a double guard rail.
    d.hoop(O+5.23f*up,13.f,.29f,steel);
    d.hoop(O+5.4f*up,12.94f,.07f,ink);
    d.hoop(O+5.13f*up,11.09f,.15f,amber,power,true);
    for(float y:{5.88f,6.32f}) d.hoop(O+y*up,11.12f,.065f,brass,0,true);
    for(int j=0;j<32;++j){
        float a=j*pi/16;
        vec3 radial(std::sin(a),0,std::cos(a));
        d.part(O+radial*5.515f+up*5.86f,{.064f,.98f,.068f},steel,0,a);
        d.part(O+radial*5.9f+up*5.04f,{.135f,.12f,1.16f},ink,0,a);
        if(j%4==0){
            d.tube(O+radial*6.19f+up*7.57f,.128f,4.42f,steel);
            d.part(O+radial*6.94f+up*5.18f,{.9f,.24f,2.16f},ink,0,a);
        }
        if(j%2==0){
            d.part(O+radial*1.57f+up*8.08f,{.25f,3.39f,.37f},steel,0,a);
            d.part(O+radial*1.36f+up*7.96f,{.085f,2.44f,.08f},cyan,power, a);
        }
    }
    // Keep feet and rays outside the pipe and grille envelopes.
    for(float side:{-1.f,1.f}){
        d.solid({O.x+side*7.62f,2.37f,O.z},{.85f,4.74f,15.94f},ink).mesh=Mesh::Hidden;
        for(int j=1;j<=3;++j)
            for(float dx:{-.37f,.37f})
                d.solid({O.x+side*j*2.10f+dx,4.88f,-69.12f},{.46f,9.76f,.46f},ink).mesh=Mesh::Hidden;
    }
    // Bundled supply risers, compression collars and copper return lines.
    for(int i=-3;i<=3;++i){
        float x=3.2f+i*2.10f;
        d.part({x,4.85f,-69.54f},{1.93f,9.38f,.25f},ink);
        if(i==0) continue;
        for(float dx:{-.37f,.37f}){
            vec3 p(x+dx,4.92f,-69.12f);
            d.tube(p,.48f,9.76f,dx<0?copper:steel);
            for(float y:{.46f,3.62f,5.11f,8.93f})
                d.tube({p.x,y,p.z},.61f,.17f,rubber);
        }
        d.part({x,3.54f,-68.76f},{1.54f,.073f,.12f},amber,power);
        d.part({x,7.62f,-68.76f},{.099f,2.94f,.15f},cyan,power);
    }
    for(float sign:{-1.f,1.f}){
        float x=O.x+sign*7.62f;
        for(int j=0;j<6;++j){
            float z=-55.1f-2.62f*j;
            d.part({x,4.88f,z},{.48f,9.62f,.36f},steel);
            d.part({x-sign*.26f,2.63f,z},{.06f,2.64f,.103f},amber,power);
            d.part({x-sign*.26f,7.53f,z},{.069f,2.76f,.18f},white,power);
        }
        for(float y:{.55f,4.29f,4.72f,8.19f})
            d.tube({x-sign*.12f,y,O.z},.285f,15.8f,y==4.29f?brass:steel,Axis::Z);
        for(float z:{-58.f,-65.4f}){
            vec3 p(O.x+sign*4.16f,4.89f,z);
            d.tube(p,.74f,.28f,ink);
            d.tube(p-.15f*up,.54f,.036f,white,Axis::Y,1.3f+on*.51f);
        }
        vec3 p(O.x+sign*4.16f,4.64f,-65.4f);
        s.spotLights.push_back({{p,sign<0?vec3(1,.67f,.35f):white,41+on*24,9},
                              p+vec3(-sign*.91f,-4,-.48f),.44f,.85f});
        d.stripes({O.x+sign*2.95f,.008f,-56.13f},2.21f);
    }
    for(float y:{6.9f,7.22f,9.13f}) d.hoop(O+y*up,3.8f,.15f,steel);
    for(int j=-3;j<=3;++j)
        d.part({3.2f+j*2.17f,9.6f,-61.7f},{.28f,.37f,16.18f},steel);
}
