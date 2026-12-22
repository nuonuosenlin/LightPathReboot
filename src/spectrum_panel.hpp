#pragma once
#include <algorithm>

// Pointer and display use the same layout, even on high-DPI screens.
struct SpectrumPanel {
    static float scale(int w,int h) { return std::min(w/680.f,h/480.f); }
    static float originX(int w,float s) { return w-305*s; }
    static float originY(int h,float s) { return (h-350*s)*.5f; }
    static int plateAt(int w,int h,double x,double y){
        if(w<=0 || h<=0) return -1;
        float s=scale(w,h)*.86f;
        x=(x-originX(w,s))/s;
        y=(y-originY(h,s))/s;
        for(int i=0;i<5;++i)
            if(x>=16 && x<268 && y>=90+i*36 && y<121+i*36) return i;
        return -1;
    }
};
