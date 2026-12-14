#pragma once
#include "scene.hpp"
#include <glad/gl.h>
#include <glm/vec3.hpp>
#include <algorithm>
#include <cmath>
#include <string>

// Draw a small pixel display in the same logical coordinates used for pointer input.
struct SpectrumPanel {
    int drag=-1;
    static float scale(int w,int h) { return std::min(w/680.f,h/480.f); }
    static float originX(int w,float s) { return w-305*s; }
    static float originY(int h,float s) { return (h-289*s)*.5f; }

    glm::vec3 update(int w,int h,double x,double y,bool pressed,bool held,glm::vec3 rgb){
        if(!held || w<=0 || h<=0){ drag=-1; return rgb; }
        float s=scale(w,h);
        x=(x-originX(w,s))/s;
        y=(y-originY(h,s))/s;
        if(pressed && x>=37 && x<=223){
            for(int i=0;i<3;++i)
                if(std::abs(y-112-i*39)<15) drag=i;
        }
        if(drag>=0) rgb[drag]=std::round(std::clamp((x-45)/170.,0.,1.)*100.)*.01f;
        return rgb;
    }

    void draw(int w,int h,glm::vec3 rgb,bool hit,bool match) const {
        using glm::vec3;
        const float s=scale(w,h);
        auto rect=[&](float x,float y,float width,float height,vec3 c){
            int x0=int(originX(w,s)+x*s),y0=int(originY(h,s)+y*s);
            int x1=int(originX(w,s)+(x+width)*s),y1=int(originY(h,s)+(y+height)*s);
            glScissor(x0,h-y1,std::max(1,x1-x0),std::max(1,y1-y0));
            glClearColor(c.r,c.g,c.b,1);
            glClear(GL_COLOR_BUFFER_BIT);
        };
        // 5 columns of 7 bits per glyph, least significant bit at the top.
        static constexpr unsigned char font[][5]={
            {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},{24,20,18,127,16},
            {39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30},
            {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},
            {127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},
            {127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},
            {127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},
            {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},{7,8,112,8,7},{97,81,73,69,67}
        };
        auto label=[&](int x,int y,const std::string& str,vec3 color){
            for(char c:str){
                if(c!=' '){
                    const auto& glyph=font[c>='A'?c-'A'+10:c-'0'];
                    for(int i=0;i<5;++i) for(int j=0;j<7;++j)
                        if(glyph[i]&(1<<j)) rect(x+2*i,y+2*j,2,2,color);
                }
                x+=12;
            }
        };
        const vec3 ink(.85f,.93f,1), cyan(.32f,.87f,1), dim(.47f,.62f,.75f);
        const vec3 colors[]={{1,.34f,.38f},{.28f,.94f,.68f},{.34f,.62f,1}};
        glEnable(GL_SCISSOR_TEST);
        rect(0,0,284,289,{.04f,.075f,.135f});
        rect(0,0,284,3,cyan);
        label(18,19,"02  SPECTRUM",cyan);
        label(18,56,"TARGET",dim);
        rect(98,51,37,24,lab::amberTarget);
        label(153,56,"LIVE",dim);
        rect(224,51,40,24,rgb);
        for(int i=0;i<3;++i){
            int y=112+i*39, n=int(std::round(rgb[i]*100));
            label(18,y-7,std::string(1,"RGB"[i]),colors[i]);
            rect(45,y-3,170,6,{.15f,.21f,.29f});
            if(n) rect(45,y-3,rgb[i]*170,6,colors[i]);
            rect(43+lab::amberTarget[i]*170,y-14,4,5,dim);
            rect(42+rgb[i]*170,y-8,6,16,ink);
            label(230,y-7,std::to_string(n),ink);
        }
        label(18,225,match?"MATCH":hit?"ADJUST RGB":"CHECK BEAM",match?colors[1]:cyan);
        label(18,258,"E  DONE    C  CLEAR",dim);
        glDisable(GL_SCISSOR_TEST);
    }
};
