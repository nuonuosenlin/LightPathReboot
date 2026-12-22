#pragma once
#include "laboratory.hpp"
#include <algorithm>

struct Story {
    static constexpr float length=13.f;
    unsigned seen=0;
    int line=-1;
    float remaining=0, film=-1;
    bool played=false;
    bool running() const { return film>=0; }
    void update(float dt,Area room,glm::vec3 eye,bool locked,bool complete,bool skip,bool replay){
        if(running()){
            film+=dt;
            if(skip || film>=length) film=-1;
            return;
        }
        if((!played && locked) || (complete && replay)){
            film=0;
            played=true;
            remaining=0;
            return;
        }
        if(played) return;
        remaining=std::max(0.f,remaining-dt);
        int id=int(room);
        if(seen&(1u<<id)){
            if(room==Area::Reflection && eye.x< -2 && eye.z>2) id=5;
            if(room==Area::Filter && eye.x<0 && eye.z< -29) id=6;
        }
        if(!(seen&(1u<<id)) && (remaining<=0 || id<5)){
            seen|=1u<<id;
            line=id;
            remaining=5;
        }
    }
};
