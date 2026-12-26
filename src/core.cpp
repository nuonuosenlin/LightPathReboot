#include "scene.hpp"
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <cmath>

void lab::appendCoreRoom(Scene& s, const Setup& setup)
{
    using glm::vec3;
    s.power=setup.power;
    s.charge=setup.charge;
    s.reboot=setup.reboot;
    const float on=s.reboot;
    const vec3 dark(.055f,.084f,.14f), steel(.27f,.35f,.45f), ice(.25f,.78f,1), white(.82f,.94f,1);
    auto solid=[&](vec3 p,vec3 size,vec3 color)->Box& {
        s.boxes.push_back({p,size,color});
        s.boxes.back().material=color==steel?Material::Steel:Material::Coating;
        return s.boxes.back();
    };
    auto trim=[&](vec3 p,vec3 size,vec3 color,float emission=0.f)->Box& {
        s.details.push_back({p,size,color,0,emission});
        auto& part=s.details.back();
        part.material=color==steel?Material::Steel:Material::Coating;
        part.metalness=.62f;
        part.roughness=.32f;
        return part;
    };
    auto round=[&](vec3 p,float diameter,float height,vec3 color,float emission=0.f,
                   Mesh mesh=Mesh::Cylinder,Axis axis=Axis::Y)->Box& {
        auto& part=trim(p,{diameter,height,diameter},color,emission);
        part.mesh=mesh;
        part.axis=axis;
        return part;
    };
    reactorHall(s,on);
    const auto C=reactor;
    // The deck is split around the glazed inspection well.
    const vec3 deck(.165f,.215f,.265f);
    for(float side:{-1.f,1.f}){
        solid({C.x+side*5.05f,-.14f,C.z},{6.1f,.28f,16.4f},deck).tiled=true;
        solid({C.x,-.14f,C.z+side*5.1f},{4,.28f,6.2f},deck).tiled=true;
    }
    solid({C.x,-.026f,C.z},{4,.052f,4},ice).opacity=.086f;
    solid({3.2f,9.93f,-61.7f},{16.25f,.26f,16.4f},dark);
    solid({-2.8f,4.9f,-53.61f},{4,9.8f,.2f},dark);
    solid({6.7f,4.9f,-53.61f},{9,9.8f,.2f},dark);
    solid({.7f,6.5f,-53.61f},{3,6.6f,.2f},dark);
    for(float x:{11.24f,-4.84f})
        solid({x,4.9f,-61.7f},{.24f,9.8f,16.4f},dark);
    solid({3.2f,4.9f,-69.8f},{16.25f,9.8f,.24f},dark);
    // Backlit 04 above the green station.
    for(float x:{2.56f,3.03f,3.81f})
        trim({x,3.54f,-69.19f},{.085f,1.04f,.055f},ice,2);
    for(float y:{3.06f,4.02f})
        trim({2.79f,y,-69.19f},{.48f,.084f,.055f},ice,2);
    trim({3.36f,3.77f,-69.19f},{.085f,.57f,.055f},ice,2);
    trim({3.6f,3.5f,-69.19f},{.56f,.085f,.055f},ice,2);

    const vec3 up(0,1,0);
    const vec3 hit[]={C-vec3(5,0,0),C-vec3(0,0,5.1f),C+vec3(5,0,0)};
    const vec3 source[]={{-.10f,1.44f,-66.9f},{0,1.44f,-66.8f},{8.2f,1.44f,-64.85f}};
    const vec3 tint[]={{1,.025f,.012f},{.012f,1,.07f},{.03f,.17f,1}};
    const auto receiver=s.boxes.size();
    solid(C,vec3(1.04f),dark).mesh=Mesh::Hidden;
    solid(C-up*.99f,{1.8f,.9f,1.8f},dark).mesh=Mesh::Hidden;
    const vec3 console=C+vec3(0,-.79f,3.4f);
    auto& desk=solid(console,{1.46f,1.3f,.63f},dark);
    desk.control=Control::Console;
    desk.bevel=true;
    trim(console+up*.62f,{1.53f,.085f,.69f},steel).bevel=true;
    trim(console+vec3(0,.26f,.32f),{1.31f,.54f,.035f},steel);
    for(float side:{-1.f,1.f}){
        trim(console+vec3(side*.69f,-.19f,.335f),{.065f,.78f,.04f},steel).bevel=true;
        for(float y:{-.48f,.52f})
            round(console+vec3(side*.68f,y,.361f),.038f,.03f,dark,0,Mesh::Cylinder,Axis::Z);
    }
    for(int j=0;j<7;++j)
        trim(console+vec3(0,-.45f+j*.043f,.337f),{.75f,.018f,.036f},steel);
    const vec3 corner(-1.8f,1.44f,-66.9f);
    auto mirror=[&](vec3 point,vec3 normal,Control c,vec3 color){
        vec3 p=point-glm::normalize(normal)*mirrorFaceOffset;
        auto first=s.boxes.size();
        addMirrorHead(s,p,glm::radians(setup.optics[c]));
        solid(p-up*.94f,{.87f,1,.87f},dark).mesh=Mesh::Hidden;
        for(auto j=first;j<s.boxes.size();++j){
            s.boxes[j].control=c;
            if(s.boxes[j].emission>0) s.boxes[j].color=color;
        }
        round(p-up*1.34f,1.13f,.19f,steel);
        round(p-up*1.23f,1.07f,.042f,color,2);
        round(p-up*.83f,.69f,.82f,dark);
        round(p-up*.51f,.73f,.1f,steel);
        round(p-up*.59f,.705f,.05f,color,2);
        for(int j=0;j<12;++j){
            float angle=glm::radians(j*30.f);
            vec3 radial(glm::sin(angle),0,glm::cos(angle));
            auto& rib=trim(p-up*.95f+radial*.35f,{.052f,.49f,.046f},steel);
            rib.yaw=angle;
        }
        for(int j=0;j<6;++j){
            float angle=glm::radians(j*60.f);
            round(p-up*1.235f+vec3(glm::sin(angle),0,glm::cos(angle))*.45f,.055f,.026f,steel);
        }
    };
    mirror(corner,{1,0,1},Control::RedRelay,tint[0]);
    mirror(hit[0],{1,0,-1},Control::Red,tint[0]);
    mirror(hit[2],{-1,0,-1},Control::Blue,tint[2]);
    // A baffle blocks the direct diagonal shortcut from the red relay.
    solid({-.52f,1.19f,-64.58f},{1.08f,2.38f,.39f},steel).bevel=true;
    trim({-.52f,2.39f,-64.58f},{1.08f,.04f,.37f},tint[0],1);
    vec3 rack{8.2f,1.44f,-63.34f};
    auto carrier=[&](vec3 p,vec3 size){
        solid(p,size,dark).control=Control::BlueFilter;
    };
    carrier(rack-up*.96f,{1.21f,.96f,.59f});
    carrier(rack+up*.47f,{1.21f,.08f,.59f});
    for(float side:{-1.f,1.f})
        carrier(rack+vec3(side*.52f,0,0),{.12f,.95f,.56f});
    auto& clear=solid(rack,{.91f,.86f,.028f},ice);
    clear.surface=Surface::Glass;
    clear.opacity=.08f;
    clear.control=Control::BlueFilter;
    addPlates(s,rack,setup.blueFilters,Control::BlueFilter);
    for(int i:{0,2}){
        vec3 in=i==0?vec3(-1,0,0):vec3(0,0,1);
        auto axis=i==0?Axis::X:Axis::Z;
        solid(source[i]-up*.51f-in*.4f,{.79f,1.86f,.79f},dark).bevel=true;
        round(source[i],.58f,.19f,steel,0,Mesh::Cylinder,axis);
        for(int j=0;j<5;++j)
            round(source[i]-in*(.12f+.065f*j),.61f,.032f,steel,0,Mesh::Cylinder,axis);
        round(source[i]-in*.45f,.49f,.16f,dark,0,Mesh::Cylinder,axis);
        round(source[i]+.1f*in,.4f,.03f,i==0?tint[i]:white,4,Mesh::Cylinder,axis);
        auto start=s.beams.size();
        auto flux=vec3(s.power[i]/3.f)*(i==0?vec3(1,0,0):vec3(1));
        auto end=traceBeam(s,source[i]+in*.12f,in,flux);
        auto count=s.beams.size()-start;
        bool arrived=end && end->boxIndex==receiver;
        if(i==0){
            s.redRelay=count>=3 && glm::distance(s.beams[start+1].end,hit[0])<.48f;
            if(s.redRelay && arrived && count==3) s.mix.r=s.beams.back().color.r;
        }else if(arrived){
            auto light=s.beams.back().color;
            s.blueArrived=true;
            if(light.r<.075f*light.b && light.g<.075f*light.b && light.b>.55f*flux.b)
                s.mix.b=light.b;
        }
    }
    appendGreenBench(s,setup,receiver);
    if(s.green.prismActive())
        s.mix.g=.81f*(s.power.g/3.f)*s.green.receivedHits/7.f;
    for(int i=0;i<3;++i){
        for(int j=0;j<5;++j){
            bool lit=j<s.power[i];
            vec3 pos=console+vec3(.43f*(i-1),.09f+.085f*j,.35f);
            trim(pos,{.35f,.053f,.034f},lit?tint[i]:dark,lit?2.f:0);
            trim(console+vec3(.43f*(i-1),.67f,.19f-.097f*j),{.35f,.016f,.063f},lit?tint[i]:dark,lit?1.7f:0);
        }
        s.lights.push_back({hit[i]+up*.63f,tint[i],1.8f+s.power[i]*.63f,4});
        vec3 path=glm::normalize(hit[i]-C);
        for(int j=0;j<12;++j){
            auto& tick=trim(C+path*(1.38f+.25f*j)-up*1.429f,{.08f,.02f,.18f},tint[i],s.mix[i]>0?2.f:.19f);
            tick.yaw=i==1?0:1.5707963f;
        }
    }

    vec3 glow=s.charge>=1?white:s.mix;
    if(glm::length(glow)==0) glow=vec3(.06f,.14f,.23f);
    round(C-up*1.28f,2.36f,.32f,dark);
    round(C-up*1.09f,2.17f,.07f,steel);
    for(int j=0;j<16;++j){
        float angle=glm::radians(j*22.5f);
        vec3 radial(glm::sin(angle),0,glm::cos(angle));
        round(C-up*1.044f+radial*.96f,.073f,.035f,steel);
        auto& lug=trim(C-up*1.23f+radial*1.12f,{.18f,.15f,.18f},steel);
        lug.yaw=angle;
    }
    round(C-up*.95f,1.68f,.22f,dark);
    round(C-up*.82f,1.49f,.05f,glow,2,Mesh::Ring);
    round(C,1.04f,1.04f,glow,.36f+s.charge*.18f,Mesh::Sphere);
    round(C,1.23f,1.23f,ice,0,Mesh::Sphere).opacity=.13f;
    for(float sign:{-1.f,1.f}){
        round(C+up*sign*.62f,1.49f,.068f,steel,0,Mesh::Ring);
        round(C+up*sign*.68f,1.46f,.032f,glow,2,Mesh::Ring);
    }
    for(int j=0;j<3;++j){
        float diameter=2.75f+j*1.63f;
        float wave=std::clamp(on*5-j,0.f,1.f);
        round(C-up*1.432f,diameter,.013f,ice,.32f+wave*1.65f,Mesh::ThinRing);
        round(C+up*(4.65f+.53f*j),diameter,.155f,steel,0,Mesh::Ring);
        round(C+up*(4.56f+.53f*j),diameter,.036f,ice,.72f+wave*1.4f,Mesh::ThinRing);
    }
    for(int j=0;j<60;++j){
        float a=j*.104719755f;
        bool major=j%5==0;
        vec3 radial(std::sin(a),0,std::cos(a));
        auto& tick=trim(C+radial*2.77f-up*1.43f,{major?.062f:.025f,.016f,major?.21f:.09f},
                        major?white:ice,j<60*s.charge?1.7f:.16f);
        tick.yaw=a;
    }
    round(C+up*6.9f,2.55f,2.82f,dark);
    round(C+up*5.46f,1.56f,.05f,glow,2,Mesh::Ring);
    if(s.charge>0){
        float height=5.48f*s.charge;
        round(C+up*(height*.5f),.045f+on*.16f,height,white,2.6f);
        for(int i=0;i<8;++i){
            float a=i*.785398f+on*3;
            vec3 p=C+.46f*vec3(std::cos(a),0,std::sin(a));
            round(p+up*(height*.5f),.019f,height,ice,1.26f);
        }
    }
    s.lights.push_back({C+up*.19f,glow,4+on*6,6});
    s.lights.push_back({C+up*2.8f,white,8+on*12,9});
    s.lights.push_back({console+up*2.8f,ice,5+on*5,6});
}
