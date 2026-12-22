#pragma once
#include <glm/vec4.hpp>
#include <vector>
#include <cstdint>
#include <stdexcept>
#include <cmath>

// Each 36 m lot holds a header and pairs of min/max corners. Heights are
// relative to the quay. The shader traverses the same lots for every camera.
namespace harbor {
constexpr int side=48, stride=25;
enum Finish { Office=1, Glass, Concrete, Roof, Steel, Beacon, Hull, Cabin, Cargo, Lamp, Crown };
inline auto build(){
    std::vector<glm::vec4> map(side*side*stride);
    uint32_t rng=7963;
    auto rand01=[&](){rng=1664525u*rng+1013904223u;return (rng>>8)/16777216.f;};
    for(int j=-24;j<24;++j) for(int i=-24;i<24;++i){
        float x=36.f*(i+1),z=4+36.f*j;
        auto* lot=map.data()+stride*((j+24)*side+i+24);
        float seed=rand01();
        float inlet=std::abs(z-.47f*x)+.145f*x;
        if(i<=-11 && inlet<25) continue;
        auto add=[&](float dx,float dz,float bottom,float w,float depth,float height,Finish type){
            int n=int(lot[0].x);
            if(n>=stride/2 || std::abs(dx)+w*.5f>18 || std::abs(dz)+depth*.5f>18)
                throw std::logic_error("Harbor lot overflow");
            lot[1+2*n]={x+dx-w*.5f,bottom,z+dz-depth*.5f,float(type)};
            lot[2+2*n]={x+dx+w*.5f,bottom+height,z+dz+depth*.5f,seed};
            lot[0].x++;
        };
        if(i>=-10 && i<=-3){
            if(i==-10 && j==-2){
                // Join the light station to the waterfront without obstructing the channel.
                add(0,0,-1,36,6,2,Roof);
            }else if(i==-9 && j==-2){
                add(-13.25f,0,-1,9.5f,6,2,Roof);
                // Light station on the breakwater.
                add(0,0,-1,17,15,3,Roof);
                add(0,0,2,9,9,6,Concrete);
                add(0,0,8,7,7,7,Cargo);
                add(0,0,15,6,6,8,Concrete);
                add(0,0,23,5,5,5,Cargo);
                add(0,0,28,8,8,1,Roof);
                add(0,0,29,4,4,3,Beacon);
                add(0,0,32,6,6,1,Roof);
                add(0,0,33,1,1,3,Steel);
            }else if((i==-3 && (j==-1 || j==2 || j==-5)) || (i==-10 && j!=-4 && j%4==0)){
                float dir=i==-3?1.f:-1.f;
                add(0,0,-1,36,11,1.7f,Concrete);
                for(float dz:{-4.5f,4.5f}){
                    add(-16*dir,dz,.7f,.52f,.52f,3.5f,Steel);
                    add(-16*dir,dz,4.2f,.83f,.83f,.72f,Beacon);
                }
                if(i==-10 || j==2){
                    for(float dx:{-3.f,3.f}) add(dx,-1,.7f,1.45f,2,17,Steel);
                    add(4*dir,-1,17.7f,26,1.8f,1.7f,Steel);
                    add(0,-1,19.4f,1.4f,1.55f,5,Steel);
                    add(-7*dir,-1,19.4f,5,3,2.6f,Cargo);
                    add(14*dir,-1,7,.17f,.17f,10.7f,Steel);
                    add(0,-1,24.4f,.65f,.65f,.9f,Lamp);
                }
            }else if((i==-6 && j==-3) || (i==-8 && j==1) || (i==-5 && j==-8)){
                add(0,0,-1,9,28,3.2f,Hull);
                add(0,-15,0,6,2,2.2f,Hull);
                add(0,0,2.2f,8.3f,27,.55f,Concrete);
                add(0,8,2.75f,7,6,4,Cabin);
                add(0,8,6.75f,7.6f,6.6f,.6f,Roof);
                add(0,8,7.35f,.42f,.42f,4,Steel);
                add(0,8,11.35f,.8f,.8f,.6f,Lamp);
                for(int k=0;k<3;k++) add(0,-10+6*k,2.75f,7,5.5f,2.5f+(k==1?2:0),Cargo);
            }else if((i==-7 || i==-5) && j%3==0){
                add(0,0,-1,2,2,1.6f,Hull);
                add(0,0,.6f,.6f,.6f,2,Steel);
                add(0,0,2.6f,.85f,.85f,1,Beacon);
            }
            continue;
        }
        if(i==-1 && std::abs(z+14)<55) continue;
        float range=std::hypot(x,z);
        bool shore=i==-11 || i==-2;
        bool peak=(i==-12 && j==0) || (i==-13 && j==-10) || (i==-14 && j==7) || (i==6 && j==-2);
        if(shore){
            add(i==-2?-12:12,13,0,.26f,.26f,6,Roof);
            add(i==-2?-12:12,13,6,.8f,.8f,.56f,Lamp);
        }
        if(!peak && (seed<(range>470?.51f:.31f) || (i==-2 && j==0))) continue;
        float w=15+7*rand01(),depth=14+8*rand01();
        float height=range<115?13+29*seed:shore?10+24*seed:22+68*seed*seed;
        if(i<-10 && j<=-3 && j>=-7) height*=.54f;
        if(range>525) height=12+49*seed;
        if(range>265 && range<=525){
            float cluster=.5f+.5f*std::cos(.033f*z+.004f*x);
            height*=.34f+.76f*cluster;
            if(i<=-11 && inlet<88) height*=.55f;
        }
        if(peak){
            height=j==0?131:107;
            add(0,0,0,22,22,height-38,Glass);
            add(0,0,height-38,22,22,1,Crown);
            add(0,0,height-37,17,17,24,Glass);
            add(0,0,height-13,17,17,1,Crown);
            add(0,0,height-12,11,11,12,Roof);
            add(0,0,height,.95f,.95f,17,Steel);
            add(0,0,height+17,1.3f,1.3f,1.3f,Lamp);
        }else{
            add(0,0,0,w,depth,height,rand01()<.48f?Glass:Office);
            if(range<520){
                add(0,0,height,w+.45f,depth+.45f,.8f,Roof);
                add(-2,1,height+.8f,w*.48f,depth*.48f,2+seed*3,Concrete);
                if(range<100){
                    float h=height+2.8f+seed*3;
                    add(-2,1,h,w*.48f+.3f,depth*.48f+.3f,.23f,Roof);
                    for(float dz:{-4.f,0.f,4.f}) add(w*.32f,dz,height+.8f,2.1f,2.6f,1.1f,Roof);
                    add(-w*.46f,depth*.42f,height+.8f,.15f,.15f,6,Roof);
                    add(-w*.46f,depth*.42f,height+6.8f,.36f,.36f,.44f,Lamp);
                }
                if(seed>.68f && range>=100) add(w*.39f,0,height+.8f,1,1,.8f,Lamp);
            }
        }
    }
    return map;
}
}
