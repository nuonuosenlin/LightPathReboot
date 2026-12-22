#pragma once

#include <glm/vec3.hpp>
#include <cmath>

namespace lab {
inline constexpr float eyeHeight = 1.62f;
inline constexpr float playerHeight = 1.78f;
inline constexpr float playerRadius = 0.28f;
}

struct PlayerPose {
    glm::vec3 eye;
    float yaw = 0.0f;
    float stride = 0.0f;

    glm::vec3 feet() const { return {eye.x, eye.y - lab::eyeHeight, eye.z}; }
};

struct PlayerPart {
    glm::vec3 center;
    glm::vec3 size;
    glm::vec3 color;
    bool lowerBody = false;
    float pitch = 0;
    float roughness = .72f;
    float emission = 0;
};

inline constexpr glm::vec3 suitColor{0.12f, 0.19f, 0.22f};
inline constexpr glm::vec3 bootColor{0.045f, 0.055f, 0.064f};
inline glm::vec3 pitchVector(glm::vec3 p, float angle)
{
    const float c=std::cos(angle), s=std::sin(angle);
    return {p.x,c*p.y-s*p.z,s*p.y+c*p.z};
}

// All body volumes share one pose for the mirror, shadows and beam intersections.
template<class Visit>
void visitSuit(const PlayerPose& pose, Visit visit)
{
    using glm::vec3;
    constexpr vec3 ceramic{.79f,.85f,.86f}, stripe{.09f,.78f,.93f}, gold{1,.45f,.085f};
    visit(PlayerPart{{0,1.635f,0},{.239f,.29f,.236f},ceramic,false,0,.28f});
    visit(PlayerPart{{0,1.649f,-.055f},{.233f,.158f,.161f},{.018f,.054f,.084f},false,0,.095f});
    visit(PlayerPart{{0,1.688f,-.115f},{.147f,.012f,.025f},stripe,false,0,.22f,.65f});
    visit(PlayerPart{{0,1.508f,0},{.29f,.109f,.25f},bootColor});
    visit(PlayerPart{{0,1.24f,0},{.446f,.59f,.284f},suitColor});
    visit(PlayerPart{{0,1.348f,0},{.455f,.354f,.31f},ceramic});
    visit(PlayerPart{{0,1.32f,-.155f},{.017f,.272f,.016f},bootColor});
    visit(PlayerPart{{.106f,1.353f,-.137f},{.079f,.031f,.023f},stripe,false,0,.27f,.96f});
    visit(PlayerPart{{0,1.02f,0},{.385f,.106f,.287f},bootColor});
    visit(PlayerPart{{0,1.025f,-.14f},{.094f,.065f,.032f},gold});
    visit(PlayerPart{{0,.899f,0},{.38f,.29f,.268f},suitColor});
    for(float side : {-1.f,1.f}){
        visit(PlayerPart{{side*.116f,1.635f,0},{.044f,.124f,.10f},suitColor});
        auto limb=[&](bool leg, float y, vec3 size, vec3 color,float z=0.f){
            float a=side*pose.stride*(leg?.215f:-.32f);
            float pivot=leg?.905f:1.421f;
            vec3 joint{side*(leg?.096f:.216f),pivot,0};
            auto p=joint+pitchVector({0,y-pivot,z},a);
            if(leg) p.y-=.82f*(1.f-std::cos(a));
            visit(PlayerPart{p,size,color,leg,a});
        };
        limb(false,1.301f,{.134f,.365f,.163f},ceramic);
        limb(false,1.303f,{.138f,.076f,.164f},gold);
        limb(false,1.134f,{.116f,.143f,.125f},bootColor);
        limb(false,1.028f,{.118f,.272f,.129f},ceramic,-.024f);
        limb(false,.946f,{.12f,.071f,.125f},suitColor,-.032f);
        limb(false,.863f,{.102f,.176f,.118f},bootColor,-.048f);
        limb(true,.684f,{.18f,.495f,.205f},suitColor);
        limb(true,.458f,{.167f,.166f,.171f},bootColor);
        limb(true,.46f,{.148f,.16f,.086f},ceramic,-.073f);
        limb(true,.283f,{.153f,.353f,.17f},suitColor);
        limb(true,.194f,{.154f,.046f,.168f},stripe);
        limb(true,.084f,{.174f,.16f,.268f},bootColor,-.05f);
    }
}
