#include "scene.hpp"
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <cmath>

using glm::vec3;

vec3 lab::prismNormal(int face,float yaw)
{
    float a=glm::radians(180.f-120.f*face)-yaw;
    return {glm::cos(a),0,glm::sin(a)};
}

// A continuous gameplay dispersion curve. The central quadratic passes
// through the three calibrated detector indices. Smooth tails keep the
// visible extremities within the bench at the design angle.
float lab::glassIndex(float nm)
{
    if(nm<450) return 1.62f+.036f*(1.f-std::exp((nm-450)*.0006982456f/.036f));
    if(nm>640) return 1.50f-.037f*(1.f-std::exp((640-nm)*.0005649123f/.037f));
    float d=nm-540;
    return 1.56f+d*(-.00063508772f+.0000003508772f*d);
}

// Display-referred wavelength palette, interpolated in linear RGB.
// RGB is only used for presentation, never to choose the optical path.
vec3 lab::spectralColor(float nm)
{
    struct Stop { float nm; vec3 color; };
    static constexpr Stop stops[]={
        {380,{.025f,0,.08f}}, {405,{.25f,.001f,1}}, {430,{.062f,.002f,1}},
        {455,{.003f,.025f,1}}, {480,{.001f,.39f,1}}, {495,{0,1,.82f}},
        {515,{.001f,1,.09f}}, {540,{.025f,1,.002f}}, {565,{.53f,1,0}},
        {580,{1,.86f,0}}, {600,{1,.25f,0}}, {620,{1,.058f,0}},
        {645,{1,.006f,.001f}}, {690,{.67f,0,0}}, {735,{.12f,0,0}}, {780,{.004f,0,0}}
    };
    const Stop* prev=stops;
    for(const auto& stop:stops){
        if(nm<=stop.nm){
            if(prev==&stop) return stop.color;
            float t=(nm-prev->nm)/(stop.nm-prev->nm);
            return prev->color*(1.f-t)+stop.color*t;
        }
        prev=&stop;
    }
    return prev->color;
}

namespace {
constexpr vec3 dark{.047f,.066f,.103f}, alloy{.33f,.42f,.52f}, porcelain{.69f,.76f,.81f};
constexpr vec3 ice{.18f,.84f,1}, gold{1,.49f,.105f};
constexpr vec3 source{-3.26f,1.44f,-41};
constexpr vec3 green{.075f,1,.23f};
constexpr float halfGap=.057f, plateDepth=.042f, panelHalf=2.58f;
constexpr float benchYaw=45.44858f;

vec3 rotated(vec3 v,float angle)
{
    float c=glm::cos(angle),s=glm::sin(angle);
    return {v.x*c+v.z*s,v.y,v.z*c-v.x*s};
}

// Fixed bench axes. Shifting the two opaque blade edges changes the actual
// aperture, including the path through the full thickness of the plate.
struct Bench {
    float yaw=glm::radians(benchYaw);
    vec3 forward=rotated({1,0,0},yaw), across=rotated({0,0,1},yaw);
    vec3 origin{.573432f,1.44f,-41.318255f};
    vec3 plate=origin+5.4f*forward;
    vec3 guide=origin+8.2f*forward;
    vec3 receiver=guide-4.06f*across;
    vec3 center=lab::prismCenter, launch=source, incident{1,0,0};
    float offset,angle,opening=halfGap,intensity=1;
    bool core=false;
    std::size_t detector=0;
    Bench(const lab::Setup& setup):offset(setup.optics[Control::Slit]*.001f),
        angle(yaw+glm::radians(setup.optics[Control::Guide])) {}
};

struct FaceHit {
    float t=30;
    int face=-1;
    vec3 normal{};
};

// Both rendering and tracing use the same right triangle. All rays are
// horizontal. On entry keep only intersections inside the other two planes.
FaceHit guideFace(const Bench& b,vec3 p,vec3 d,bool inside)
{
    vec3 v[3],n[3];
    for(int i=0;i<3;++i) v[i]=rotated(lab::guideCorners[i],b.angle);
    for(int i=0;i<3;++i){
        vec3 e=v[(i+1)%3]-v[i];
        n[i]=glm::normalize(vec3(-e.z,0,e.x));
    }
    FaceHit nearest;
    for(int i=0;i<3;++i){
        float k=glm::dot(d,n[i]);
        if(inside?k<=.00001f:k>=-.00001f) continue;
        float t=glm::dot(b.guide+v[i]-p,n[i])/k;
        if(t<=.0001f || t>=nearest.t) continue;
        vec3 local=p+d*t-b.guide;
        bool valid=true;
        for(int j=0;j<3;++j) if(glm::dot(local-v[j],n[j])>.0001f) valid=false;
        if(valid) nearest={t,i,n[i]};
    }
    return nearest;
}

void route(Scene& s,Spectrum& stats,const Bench& b,vec3 q,vec3 ray,int nm,vec3 color,float gap)
{
    const auto entry=guideFace(b,q,ray,false);
    float limit=entry.t;
    if(auto obstruction=castRay(s.boxes,q,ray,limit)) limit=obstruction->distance;
    if(s.player){
        if(auto body=intersectPlayer(*s.player,q,ray,limit)){
            limit=*body;
            if(limit<entry.t && std::abs(nm-lab::targetNm)<=lab::halfBandNm) s.playerInBeam=true;
        }
    }
    vec3 end=q+ray*limit;
    float speed=glm::dot(ray,b.forward);
    float t=speed>1e-5f?glm::dot(b.plate-q,b.forward)/speed:1e5f;
    bool passed=t>0 && t<limit &&
        std::abs(glm::dot(q+t*ray-b.plate,b.across)-b.offset)<b.opening;
    bool target=std::abs(nm-lab::targetNm)<=lab::halfBandNm;
    if(passed){
        auto cut=q+ray*t;
        s.beams.push_back({q,cut,color,nm,false,gap});
        s.beams.push_back({cut,end,color,nm,false,0,true});
        if(!stats.selectedMin) stats.selectedMin=nm;
        stats.selectedMax=nm;
        if(target) ++stats.selectedHits;
    }else s.beams.push_back({q,end,color,nm,false,gap});
    if(entry.face<0 || limit<entry.t) return;

    float n=lab::glassIndex(float(nm));
    vec3 p=end,d=glm::refract(ray,entry.normal,1.f/n);
    bool tir=false;
    for(int bounce=0;bounce<6;++bounce){
        auto hit=guideFace(b,p,d,true);
        if(hit.face<0) return;
        vec3 next=p+hit.t*d;
        s.beams.push_back({p,next,color,nm,true,0,true});
        auto out=glm::refract(d,-hit.normal,n);
        if(bounce==0 && passed && nm==lab::targetNm && !b.core){
            s.guideEntered=true;
            s.guideIncidence=glm::degrees(std::acos(std::clamp(glm::dot(d,hit.normal),0.f,1.f)));
            s.criticalAngle=glm::degrees(std::asin(1/n));
        }
        if(glm::dot(out,out)<.5f){
            s.beams.back().totalReflection=true;
            tir=true;
            p=next;
            d=glm::reflect(d,hit.normal);
            continue;
        }
        // A successful bounce can still miss. Compare the unoccluded line
        // with the aperture before tracing the real wall and player.
        vec3 exitDir=glm::normalize(out);
        if(passed && tir && target){
            ++stats.guidedHits;
            float cosine=glm::dot(exitDir,b.across);
            if(cosine<-.0001f){
                float travel=glm::dot(b.receiver-next,b.across)/cosine;
                if(travel>0 && glm::distance(next+exitDir*travel,b.receiver)<.19f)
                    ++stats.alignedHits;
            }
        }
        auto start=s.beams.size();
        auto receiver=traceBeam(s,next,exitDir,color);
        for(auto i=start;i<s.beams.size();++i){
            s.beams[i].nm=nm;
            s.beams[i].selected=true;
        }
        auto& tail=s.beams.back();

        if(passed && tir && target && receiver && receiver->boxIndex==b.detector &&
           glm::dot(receiver->normal,b.across)>.99f && glm::distance(tail.end,b.receiver)<.19f)
            ++stats.receivedHits;
        return;
    }
}

void disperse(Scene& s,float yaw,const Bench& bench)
{
    using namespace lab;
    vec3 normal=prismNormal(0,yaw);
    auto& stats=bench.core?s.green:static_cast<Spectrum&>(s);
    vec3 incident=bench.incident;
    const auto& source=bench.launch;
    const auto& prismCenter=bench.center;
    float distance=(prismRadius-glm::dot(source-prismCenter,normal))/glm::dot(incident,normal);
    if(auto hit=castRay(s.boxes,source,incident,distance)) distance=hit->distance;
    if(s.player){
        auto body=intersectPlayer(*s.player,source,incident,distance);
        if(body){ distance=*body; s.playerInBeam=true; }
    }
    vec3 entrance=source+incident*distance;
    s.beams.push_back({source,entrance,vec3(bench.intensity)});
    if(std::abs(glm::dot(entrance-prismCenter,normal)-prismRadius)>.0001f) return;

    s.beams.reserve(s.beams.size()+4*wavelengthCount);
    std::size_t lastExit=0;
    int lastFace=-1;
    for(int nm=firstNm;nm<=lastNm;nm+=stepNm){
        const float n=glassIndex(float(nm));
        const vec3 color=spectralColor(float(nm))*bench.intensity;
        vec3 dir=glm::refract(incident,normal,1.f/n), p=entrance;
        int previous=0;
        // Inside a convex triangular section, the first outward plane is the exit.
        for(int bounce=0;bounce<6;++bounce){
            float t=10;
            int face=-1;
            for(int j=0;j<3;++j){
                if(j==previous) continue;
                vec3 out=prismNormal(j,yaw);
                float cosine=glm::dot(out,dir);
                if(cosine<=.00001f) continue;
                float d=(prismRadius-glm::dot(p-prismCenter,out))/cosine;
                if(d>.00001f && d<t){ t=d; face=j; }
            }
            if(face<0) break;
            vec3 q=p+dir*t;
            s.beams.push_back({p,q,color,nm,true});
            vec3 out=prismNormal(face,yaw);
            vec3 transmitted=glm::refract(dir,-out,n);
            if(glm::dot(transmitted,transmitted)<.5f){
                s.beams.back().totalReflection=true;
                ++stats.internalReflections;
                previous=face;
                dir=glm::reflect(dir,out);
                p=q;
                continue;
            }
            if(face==1 && bounce==0) ++stats.dispersed;
            vec3 ray=glm::normalize(transmitted);
            float gap=.003f;
            if(face==lastFace && s.beams[lastExit].nm==nm-stepNm){
                auto& prev=s.beams[lastExit];
                gap=std::min(.06f,glm::length(ray-glm::normalize(prev.end-prev.start)));
                prev.divergence=gap;
            }
            lastExit=s.beams.size();
            lastFace=face;
            route(s,stats,bench,q,ray,nm,color,gap);
            break;
        }
    }
}
}

void lab::appendPrismRoom(Scene& s,const Setup& setup)
{
    float yaw=glm::radians(setup.optics[Control::Prism]);
    Bench bench(setup);
    auto box=[&](vec3 p,vec3 size,vec3 color,float glow=0.f)->Box&{
        s.boxes.push_back({p,size,color,0,glow});
        s.boxes.back().material=color==alloy?Material::Steel:Material::Coating;
        return s.boxes.back();
    };
    auto trim=[&](vec3 p,vec3 size,vec3 color,float glow=0.f)->Box&{
        s.details.push_back({p,size,color,0,glow});
        auto& b=s.details.back();
        b.bevel=true;
        b.material=color==alloy?Material::Aluminium:color==gold?Material::Copper:Material::Coating;
        b.metalness=.47f;
        b.roughness=.32f;
        return b;
    };
    auto round=[&](vec3 p,float diameter,float length,vec3 col,Axis axis,float glow=0.f,bool ring=false)->Box&{
        auto& b=trim(p,{diameter,length,diameter},col,glow);
        b.mesh=ring?Mesh::Ring:Mesh::Cylinder;
        b.axis=axis;
        return b;
    };
    // The short passage joins the second gate to a double-height optical bench.
    box({3.2f,-.13f,-43.5f},{16.25f,.26f,15.65f},{.063f,.081f,.122f}).tiled=true;
    box({3.2f,5.52f,-43.5f},{16.25f,.24f,15.75f},dark);
    box({-.45f,2.7f,-35.77f},{8.6f,5.4f,.18f},dark);
    box({9.05f,2.7f,-35.77f},{4.4f,5.4f,.18f},dark);
    box({5.35f,4.24f,-35.77f},{3,2.32f,.18f},alloy);
    box({11.24f,2.7f,-43.5f},{.24f,5.4f,15.8f},dark);
    box({-4.76f,2.7f,-43.5f},{.06f,5.4f,15.8f},dark);
    darkroom(s);
    box({-2.8f,2.7f,prismExitZ},{4,5.4f,.3f},dark);
    box({6.7f,2.7f,prismExitZ},{9,5.4f,.3f},dark);
    box({prismExitX,4.3f,prismExitZ},{3,2.2f,.3f},dark);
    addDoor(s,prismExitX,prismExitZ,setup.prismDoor);
    box({prismExitX,-.1f,-52.4f},{3.2f,.2f,2.4f},alloy);
    box({prismExitX,3.2f,-52.4f},{3.2f,.2f,2.4f},dark);

    for(float x:{.22f,.58f,1.16f})
        trim({x,3.59f,-51.07f},{.063f,.69f,.045f},ice,1.8f);
    for(float y:{3.27f,3.91f})
        trim({.4f,y,-51.07f},{.36f,.061f,.045f},ice,1.8f);
    trim({.87f,3.74f,-51.07f},{.063f,.38f,.045f},ice,1.8f);
    trim({1.03f,3.57f,-51.07f},{.37f,.061f,.045f},ice,1.8f);
    for(float sign : {-1.f,1.f})
        box({prismExitX+sign*1.58f,1.6f,-52.4f},{.2f,3.2f,2.4f},dark);
    for(int i=0;i<7;++i){
        float z=-35.85f-2.53f*i;
        box({-4.65f,2.7f,z},{.21f,5.4f,.12f},alloy);
        trim({3.2f,5.22f,z},{15.9f,.34f,.19f},alloy);
        if(i<6){
            trim({10.99f,2.63f,z-1.27f},{.26f,4.82f,2.42f},alloy);
            trim({10.82f,2.84f,z-1.27f},{.045f,3.64f,.064f},ice,.18f);
        }
    }
    for(float x : {-2.7f,2.25f,7.8f}){
        trim({x,5.03f,-43.5f},{.58f,.19f,15.4f},dark);
        for(int j=0;j<5;++j)
            trim({x,4.92f,-37.4f-3.05f*j},{.25f,.055f,2.8f},ice,.14f);
    }
    for(float y : {.21f,4.87f}) trim({-4.55f,y,-43.5f},{.12f,.055f,15.5f},ice,.18f);
    for(int i=0;i<8;++i){
        float x=2.85f+1.08f*i;
        trim({x,2.62f,-51.03f},{1.04f,4.8f,.17f},alloy);
        trim({x,4.49f,-50.91f},{.84f,.044f,.05f},porcelain,.18f);
    }
    // 03 on the end wall and a smaller marker above the connecting passage.
    auto number=[&](vec3 p,float k){
        auto bar=[&](float x,float y,float w,float h){
            trim(p+vec3(x*k,y*k,0),{w*k,h*k,.055f},ice,1.42f);
        };
        for(float x : {-.76f,-.14f,.75f}) bar(x,0,.098f,1.18f);
        for(float y : {-.55f,.55f}){
            bar(-.45f,y,.63f,.105f);
            bar(.45f,y,.63f,.105f);
        }
        bar(.45f,0,.63f,.105f);
    };
    number({-2.59f,2.56f,-51.04f},1.42f);
    number({5.35f,3.94f,-33.46f},.61f);

    // Overhead service spine and vent panels behind the guide.
    for(int i=0;i<3;++i){
        float x=4.2f+i*2.94f;
        trim({x,3.28f,-50.89f},{2.75f,1.5f,.12f},dark);
        for(int j=0;j<6;++j)
            trim({x,2.82f+j*.15f,-50.81f},{2.45f,.055f,.06f},alloy);
        trim({x,4.12f,-50.81f},{2.44f,.032f,.054f},ice,.88f);
    }
    // Emitter, rotating optical table, and spectral selector.
    box({-3.85f,.53f,-41},{1.04f,1.06f,1.02f},alloy).bevel=true;
    trim({-3.85f,1.18f,-41},{.49f,.36f,.48f},dark);
    round({-3.87f,1.44f,-41},.65f,1.07f,porcelain,Axis::X);
    for(int i=0;i<6;++i) round({-3.41f-.059f*i,1.44f,-41},.69f,.029f,dark,Axis::X);
    round({-3.32f,1.44f,-41},.5f,.1f,dark,Axis::X);
    round({-3.276f,1.44f,-41},.29f,.032f,porcelain,Axis::X,3);
    box({-3.85f,1.4f,-41},{1.08f,.72f,.72f},dark).mesh=Mesh::Hidden;
    auto& base=box({0,.47f,-41},{1.86f,.94f,1.86f},dark);
    base.control=Control::Prism;
    base.mesh=Mesh::Hidden;
    round({0,.1f,-41},1.86f,.2f,alloy,Axis::Y);
    round({0,.48f,-41},1.54f,.79f,dark,Axis::Y);
    round({0,.73f,-41},1.56f,.067f,ice,Axis::Y,1.42f);
    round({0,.89f,-41},1.9f,.145f,alloy,Axis::Y);
    round({0,.966f,-41},1.72f,.04f,dark,Axis::Y);
    for(int i=0;i<60;++i){
        float a=glm::radians(i*6.f);
        trim({.893f*glm::sin(a),.968f,-41+.893f*glm::cos(a)},
             {.016f,.014f,i%5?.047f:.092f},i%5?porcelain:gold,.7f).yaw=a;
    }
    for(int i=0;i<6;++i){
        float angle=glm::radians(60.f*i);
        vec3 p(.69f*glm::sin(angle),.963f,-41+.69f*glm::cos(angle));
        round(p,.07f,.017f,alloy,Axis::Y);
        round(p+vec3(0,.011f,0),.034f,.009f,dark,Axis::Y);
    }
    auto& glass=trim(prismCenter,{1,.906f,1},{.27f,.74f,1},.2f);
    glass.mesh=Mesh::Prism;
    glass.yaw=yaw;
    glass.opacity=.29f;
    glass.roughness=.045f;
    glass.metalness=.05f;
    for(int i=0;i<3;++i){
        vec3 n=prismNormal(i,yaw);
        for(float h : {-.45f,.45f}){
            auto& edge=trim(prismCenter+n*prismRadius+vec3(0,h,0),
                            {1.49f,.024f,.022f},ice,1.35f);
            edge.yaw=glm::atan(n.x,n.z);
        }
        round(prismCenter-n*.86f,.023f,.92f,ice,Axis::Y,.95f);
    }

    for(int j=0;j<20;++j){
        float a=glm::radians(j*18.f);
        trim({.765f*glm::sin(a),.45f,-41+.765f*glm::cos(a)},
             {.052f,.44f,.058f},alloy).yaw=a;
    }
    // Stage 2. Sliding blades run inside a rigid orange frame.
    auto plate=[&](float x,float y,float z){
        return bench.plate+bench.forward*x+bench.across*z+vec3(0,y,0);
    };
    auto slider=[&](vec3 p,vec3 size,vec3 col)->Box&{
        auto& part=box(p,size,col);
        part.control=Control::Slit;
        part.yaw=bench.yaw;
        return part;
    };
    slider(plate(0,-1.01f,0),{.49f,.86f,2*panelHalf+.18f},dark).bevel=true;
    slider(plate(0,.58f,0),{.21f,.12f,2*panelHalf+.18f},alloy);
    for(float side:{-1.f,1.f}){
        float edge=bench.offset+side*halfGap;
        float width=panelHalf-side*edge;
        slider(plate(0,0,edge+side*.5f*width),{plateDepth,1.16f,width},{.067f,.089f,.127f});
        slider(plate(0,0,side*panelHalf),{.23f,1.19f,.1f},alloy);
        trim(plate(0,0,edge+side*.017f),{.045f,1.1f,.032f},gold,.95f).yaw=bench.yaw;
        trim(plate(0,side*.553f,bench.offset),{.245f,.095f,.25f},gold,1.36f).yaw=bench.yaw;
        trim(plate(side*.249f,-.76f,0),{.02f,.04f,5.06f},gold,1.15f).yaw=bench.yaw;
        for(int i=-12;i<=9;++i)
            trim(plate(side*.112f,.58f,.1f*i),{.018f,i%5?.038f:.087f,.012f},
                 porcelain,.42f).yaw=bench.yaw;
        trim(plate(side*.128f,.58f,bench.offset),{.02f,.1f,.032f},gold,2.f).yaw=bench.yaw;
        for(int i=0;i<5;++i)
            trim(plate(side*.25f,-1.03f-i*.055f,0),{.022f,.025f,4.93f},alloy).yaw=bench.yaw;
    }

    // Two guide rods and carriage end blocks below the spectral aperture.
    for(float side:{-1.f,1.f}){
        auto& rail=trim(plate(side*.17f,-.77f,0),{.048f,.052f,4.9f},alloy);
        rail.yaw=bench.yaw;
        for(float end:{-1.f,1.f})
            trim(plate(side*.17f,-.77f,end*2.39f),{.10f,.13f,.16f},dark).yaw=bench.yaw;
    }
    trim(plate(.19f,-.77f,bench.offset),{.15f,.18f,.25f},gold).yaw=bench.yaw;
    // A solid wall intercepts the straight sightline from the slit to the sensor.
    box(barrierCenter,barrierSize,{.12f,.157f,.216f}).bevel=true;
    for(float side:{-1.f,1.f}){
        for(float x:{-.92f,.92f})
            trim(barrierCenter+vec3(x,0,side*.428f),{.105f,2.35f,.044f},alloy);
        for(float y:{-.98f,.98f})
            trim(barrierCenter+vec3(0,y,side*.428f),{1.73f,.072f,.034f},gold,.48f);
        for(int i=-5;i<=5;++i)
            trim(barrierCenter+vec3(0,i*.143f,side*.424f),{1.61f,.071f,.035f},dark);
    }
    for(float side:{-1.f,1.f}){
        for(int i=0;i<3;++i)
            trim(barrierCenter+vec3(side*1.089f,.72f-.16f*i,0),{.025f,.047f,.63f},gold,.74f);
    }
    trim(barrierCenter+vec3(0,1.237f,0),{2.16f,.072f,.84f},alloy);

    // Receiver calibration plaque above the opaque wall, visible from the slit.
    const vec3 plaque=barrierCenter+vec3(0,1.66f,.16f);
    box(plaque,{1.98f,.69f,.23f},dark).bevel=true;
    for(float side:{-1.f,1.f})
        trim(plaque+vec3(side*.91f,0,.124f),{.039f,.55f,.025f},green,1.4f);
    constexpr int digits[]={0x6d,0x66,0x3f}; // seven-segment 540 nm
    for(int k=0;k<3;++k){
        for(int j=0;j<7;++j){
            if(!(digits[k]&(1<<j))) continue;
            float x[]={0,.118f,.118f,0,-.118f,-.118f,0};
            float y[]={.22f,.11f,-.11f,-.22f,-.11f,.11f,0};
            trim(plaque+vec3((k-1)*.39f+x[j],y[j],.125f),
                 x[j]==0?vec3(.24f,.038f,.026f):vec3(.038f,.22f,.026f),green,1.6f);
        }
    }
    // A low guard channels the approach around the right side of the screen.
    box({5.96f,.43f,-44.74f},{.15f,.86f,1.68f},alloy).bevel=true;
    trim({5.96f,.89f,-44.74f},{.17f,.05f,1.68f},gold,.98f);

    // Stage 3. The right-angle prism and its engraved edges rotate together.
    constexpr vec3 violet{.61f,.34f,1.f};
    const auto g=bench.guide;
    auto& support=box(g-vec3(0,.96f,0),{1.74f,.96f,1.74f},dark);
    support.control=Control::Guide;
    support.mesh=Mesh::Hidden;
    for(float y:{.13f,.89f})
        round({g.x,y,g.z},1.77f,.17f,alloy,Axis::Y);
    round(g-vec3(0,.99f,0),1.44f,.9f,dark,Axis::Y);
    round(g-vec3(0,.468f,0),1.57f,.014f,dark,Axis::Y);
    for(int j=0;j<18;++j){
        float a=glm::radians(j*20.f);
        trim(g+rotated({0,-.94f,.718f},a),{.044f,.51f,.041f},alloy).yaw=a;
    }
    round(g-vec3(0,.76f,0),1.47f,.066f,violet,Axis::Y,1.9f);
    for(int j=0;j<32;++j){
        float a=glm::radians(j*11.25f);
        trim(g+rotated({0,-.463f,.82f},a),{.022f,.014f,.077f},porcelain,.49f).yaw=a;
    }
    for(int i=0;i<6;++i){
        float angle=glm::radians(60.f*i);
        vec3 p=g+rotated({0,-.452f,.68f},angle);
        round(p,.06f,.017f,alloy,Axis::Y);
    }
    auto& turn=trim(g,{1,.93f,1},{.54f,.44f,.93f},.18f);
    turn.mesh=Mesh::Guide;
    turn.yaw=bench.angle;
    turn.opacity=.27f;
    turn.roughness=.045f;
    turn.metalness=.04f;
    for(int i=0;i<3;++i){
        vec3 a=rotated(guideCorners[i],bench.angle);
        vec3 b=rotated(guideCorners[(i+1)%3],bench.angle);
        round(g+a,.025f,.94f,violet,Axis::Y,1.05f);
        for(float y:{-.454f,.454f})
            trim(g+(a+b)*.5f+vec3(0,y,0),{.029f,.028f,glm::length(b-a)},
                 i==1?violet:ice,1.28f).yaw=glm::atan(b.x-a.x,b.z-a.z);
    }

    const auto r=bench.receiver;
    box(r-.41f*bench.across-vec3(0,.83f,0),{.84f,1.22f,.61f},dark).yaw=bench.yaw;
    box(r-.29f*bench.across,{.98f,.96f,.42f},alloy).yaw=bench.yaw;
    bench.detector=s.boxes.size();
    auto& detector=box(r-.025f*bench.across,{.38f,.38f,.05f},dark);
    detector.yaw=bench.yaw;
    detector.mesh=Mesh::Hidden;
    round(r-.08f*bench.across,.84f,.12f,dark,Axis::Z).yaw=bench.yaw;
    round(r-.031f*bench.across,.67f,.06f,green,Axis::Z,.72f,true).yaw=bench.yaw;

    disperse(s,yaw,bench);
    bool lit=s.prismActive();
    round(r-.025f*bench.across,.38f,.05f,lit?green:dark,Axis::Z,lit?2.8f:0).yaw=bench.yaw;
    round(r-.028f*bench.across,.51f,.065f,lit?green:alloy,Axis::Z,lit?1.62f:0,true).yaw=bench.yaw;
    // An indicator above the baffle is visible even with the receiver hidden.
    trim(barrierCenter+vec3(0,1.29f,.29f),{1.63f,.045f,.078f},lit?green:dark,lit?2.f:0);
    bool stages[]={s.split(),s.selected(),s.alignedHits>=5,lit};
    for(int i=0;i<4;++i)
        trim({prismExitX+(i-1.5f)*.39f,2.84f,-50.86f},{.305f,.07f,.055f},
             stages[i]?green:alloy,stages[i]?1.89f:.16f);
    // The support footprint seals the prism interiors against player entry.
    auto& turnProxy=box(g,{1.59f,.94f,1.59f},dark);
    turnProxy.mesh=Mesh::Hidden;
    turnProxy.control=Control::Guide;
    auto& slitProxy=slider(plate(0,0,bench.offset),{plateDepth,1.14f,2*halfGap},dark);
    slitProxy.mesh=Mesh::Hidden;
    // Broad-phase interaction volume only, after all optical tracing.
    auto& proxy=box(prismCenter,{1.73f,.92f,1.73f},dark);
    proxy.control=Control::Prism;
    proxy.mesh=Mesh::Hidden;
    for(int i=0;i<20;++i)
        trim({.7f,.007f,-42.27f-i*.42f},{.074f,.012f,.29f},ice,setup.prismDoor.unlocked?1.7f:.08f);
    s.lights.push_back({{.32f,3.23f,-40.5f},ice,3.4f,5.1f});
    s.lights.push_back({{7,3.31f,-45.7f},porcelain,5.8f,6.7f});
}



// Compact second bench. Rotate the calibrated central green ray onto -X.
// Its right-angle guide turns that ray to +Z, toward the reactor.
void lab::appendGreenBench(Scene& s,const Setup& setup,std::size_t detector)
{
    Bench b(setup);
    b.core=true;
    b.detector=detector;
    b.yaw=glm::radians(180.f);
    float spin=b.yaw-glm::radians(benchYaw);
    b.incident=rotated({1,0,0},spin);
    b.forward={-1,0,0};
    b.across={0,0,-1};
    b.guide=reactor+vec3(0,0,-5.1f);
    b.receiver=reactor+vec3(0,0,-.52f);
    b.center=b.guide-4.75f*b.forward-rotated(b.origin-prismCenter,spin);
    b.launch=b.center-b.incident*1.82f;
    b.plate=b.guide-b.forward*1.65f;
    b.angle=b.yaw+glm::radians(setup.optics[Control::Green]);
    b.offset=setup.optics[Control::GreenSlit]*.001f;
    b.opening=.034f;
    b.intensity=setup.power.g/3.f;
    float yaw=spin+glm::radians(setup.optics[Control::GreenPrism]);
    const vec3 up(0,1,0),violet(.61f,.34f,1);
    auto box=[&](vec3 p,vec3 size,vec3 color,Control c,float glow=0.f)->Box&{
        s.boxes.push_back({p,size,color,0,glow,false,Surface::Opaque,c});
        s.boxes.back().material=Material::Coating;
        return s.boxes.back();
    };
    auto detail=[&](vec3 p,vec3 size,vec3 color,float a,float glow,Mesh mesh=Mesh::Cube)->Box&{
        s.details.push_back({p,size,color,a,glow});
        s.details.back().material=color==alloy?Material::Aluminium:Material::Coating;
        s.details.back().mesh=mesh;
        return s.details.back();
    };
    box(b.launch-b.incident*.38f-up*.52f,{.72f,1.84f,.72f},dark,Control::None).yaw=spin;
    detail(b.launch,{.43f,.07f,.43f},porcelain,spin,3,Mesh::Cylinder).axis=Axis::X;
    for(bool guide:{false,true}){
        vec3 p=guide?b.guide:b.center, tint=guide?violet:ice;
        float a=guide?b.angle:yaw;
        box(p-up*.97f,{1.46f,.94f,1.46f},dark,guide?Control::Green:Control::GreenPrism).mesh=Mesh::Cylinder;
        detail(p-up*.61f,{1.50f,.07f,1.50f},tint,0,2,Mesh::Cylinder);
        detail(p-up*.49f,{1.73f,.09f,1.73f},alloy,0,0,Mesh::Cylinder);
        for(int j=0;j<12;++j){
            float angle=glm::radians(30.f*j);
            detail(p+rotated({0,-.91f,.72f},angle),{.047f,.39f,.058f},alloy,angle,0);
        }
        auto& glass=detail(p,{1,.86f,1},tint,a,.18f,guide?Mesh::Guide:Mesh::Prism);
        glass.opacity=.28f;
        glass.roughness=.04f;
        auto vertex=[&](int i){return guide?rotated(guideCorners[i],a):-2.f*prismRadius*prismNormal(i,a);};
        for(int i=0;i<3;++i){
            auto v=vertex(i),w=vertex((i+1)%3);
            detail(p+v,{.023f,.86f,.023f},tint,0,1);
            for(float h:{-.43f,.43f})
                detail(p+(v+w)*.5f+h*up,{.021f,.02f,glm::length(w-v)},tint,glm::atan(w.x-v.x,w.z-v.z),1.4f);
        }
    }
    const Control slit=Control::GreenSlit;
    box(b.plate-up*.98f,{.45f,.92f,3.44f},dark,slit).bevel=true;
    box(b.plate+up*.56f,{.20f,.12f,3.44f},alloy,slit);
    for(float side:{-1.f,1.f}){
        float edge=b.offset+side*b.opening;
        float width=1.69f-side*edge;
        box(b.plate+b.across*(edge+side*width*.5f),{.032f,1.06f,width},dark,slit);
        detail(b.plate+b.across*(edge+side*.014f),{.04f,1.05f,.023f},gold,0,1.5f);
        detail(b.plate+b.across*b.offset+up*(side*.55f),{.24f,.09f,.19f},gold,0,2);
    }
    for(int j=-7;j<=7;++j)
        detail(b.plate+b.across*(j*.1f)+up*.62f,{.18f,.013f,.015f},porcelain,0,.8f);
    disperse(s,yaw,b);
    // Picking volumes must never participate in the dispersive trace.
    box(b.guide,{1.52f,.9f,1.52f},dark,Control::Green).mesh=Mesh::Hidden;
    box(b.center,{1.62f,.9f,1.62f},dark,Control::GreenPrism).mesh=Mesh::Hidden;
    box(b.plate+b.across*b.offset,{.03f,1,2*b.opening},dark,slit).mesh=Mesh::Hidden;
}
