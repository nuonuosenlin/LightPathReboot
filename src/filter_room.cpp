#include "scene.hpp"
#include <algorithm>

#include <glm/trigonometric.hpp>
#include <glm/common.hpp>

namespace {

constexpr glm::vec3 frame{0.15f, 0.22f, 0.28f};
constexpr glm::vec3 cladding{0.32f, 0.35f, 0.38f};
constexpr glm::vec3 metal{0.34f, 0.42f, 0.48f};
constexpr glm::vec3 dark{0.055f, 0.08f, 0.10f};
constexpr glm::vec3 cool{0.45f, 0.76f, 0.96f};
constexpr auto amber = lab::amberTarget;
constexpr glm::vec3 white{1.0f, 0.99f, 0.97f};

struct FilterMaterial {
    glm::vec3 transmission;
    glm::vec3 tint;
    float opacity;
};

} // namespace

// The empty carrier is clear. Each inserted sheet has its own ray intersection.
void lab::addPlates(Scene& s,glm::vec3 center,Rack mask,Control control){
    bool blue=control==Control::BlueFilter;
    for(unsigned i=0;i<plates.size();++i){
        bool active=mask&(1u<<i);
        glm::vec3 axis=blue?glm::vec3(0,0,1):glm::vec3(1,0,0);
        auto p=center+(.075f*i-.165f)*axis;
        if(i>=2) p+=axis*.052f;
        auto size=blue?glm::vec3(.91f,.85f,.018f):glm::vec3(.018f,.88f,1.16f);
        if(active){
            Box pane{p,size,plates[i].pass,0,.28f};
            pane.surface=Surface::Glass;
            pane.transmission=plates[i].pass;
            pane.opacity=.39f;
            pane.control=control;
            s.boxes.push_back(pane);
        }
        p.y+=active?.54f:-.52f;
        size.y=.10f;
        s.details.push_back({p,size,plates[i].pass,0,active?1.25f:.16f});
    }
}

void lab::appendFilterRoom(Scene& scene, const Setup& setup)
{
    using glm::vec3;
    auto box = [&](vec3 center, vec3 size, vec3 color, float emission = 0.0f, bool tiled = false) -> Box& {
        scene.boxes.push_back({center, size, color, 0, emission, tiled});
        scene.boxes.back().material=color==metal?Material::Steel:color==cladding?Material::Plaster:
                                    color==dark?Material::Polymer:Material::Coating;
        return scene.boxes.back();
    };
    auto pane = [&](vec3 center, vec3 size, FilterMaterial material) {
        Box& glass = box(center, size, material.tint, 0.24f);
        glass.surface = Surface::Glass;
        glass.opacity = material.opacity;
        glass.transmission = material.transmission;
        glass.roughness = 0.17f;
    };

    // Six glazed bays connect the two buildings. Pane faces are also collision boundaries.
    constexpr float start = -8.65f;
    constexpr float mid = start - 6.f;
    auto phase = [&](float delay) { return std::clamp((setup.powerTime-delay)*3.f,0.f,1.f); };
    auto glass = [&](vec3 pos, vec3 size) {
        auto& part = box(pos,size,{.095f,.17f,.29f});
        part.material=Material::Glazing;
        part.opacity=.075f;
        part.roughness=.08f;
    };
    box({exitX,-.12f,mid},{4.2f,.24f,12},frame,0,true).metalness=.28f;
    glass({exitX,4.02f,mid},{4,.04f,12});
    for(float side : {-1.f,1.f}){
        float x=exitX+side*2;
        glass({x,2,mid},{.06f,4,12.25f});
        for(float y : {.14f,3.87f})
            box({x,y,mid},{.36f,.28f,12.22f},dark);
        box({x-side*.13f,1.01f,mid},{.13f,.07f,12.15f},metal).metalness=.72f;
        box({x-side*.15f,.89f,mid},{.05f,.025f,12.15f},dark);
        box({exitX+side*1.07f,3.98f,mid},{.11f,.13f,12},metal);
        for(int i=0;i<=6;++i){
            const float z=start-i*2.f;
            box({x,2,z},{.32f,4,.14f},dark);
            box({x-side*.17f,2,z},{.04f,3.5f,.054f},metal).metalness=.7f;
            if(i==6) break;
            const float on=phase(1.48f+i*.46f);
            const vec3 led=cool*(.045f+.955f*on);
            box({x-side*.19f,.21f,z-1},{.04f,.034f,1.78f},led,1.04f*on);
            box({x-side*.2f,3.77f,z-1},{.08f,.06f,1.48f},led,.64f*on);
            box({x-side*.59f,.006f,z-1},{.036f,.01f,1.93f},led,.86f*on).blocksMovement=false;
        }
    }
    for(int i=0;i<=6;++i){
        float z=start-i*2.f;
        box({exitX,3.91f,z},{4,.22f,.16f},dark);
        box({exitX,3.79f,z},{1.64f,.028f,.078f},cool,phase(1.46f+i*.43f)*.88f);
    }
    // Close the shoulders of the wider bridge around the existing doorway.
    for(float side : {-1.f,1.f}){
        box({exitX+side*1.8f,2,start+.06f},{.58f,4,.18f},frame);
        box({exitX+side*1.76f,2,filterEntranceZ},{.4f,4,.25f},frame);
    }
    box({exitX,3.85f,filterEntranceZ},{4.1f,.5f,.25f},dark);
    // Backlit 02 above the observation bay.
    const float labelZ=filterEntranceZ+.17f;
    auto glyph=[&](float x,float y,float w,float h){
        box({exitX+x,3.02f+y,labelZ},{w,h,.04f},cool,phase(3.7f)*1.8f);
    };
    for(float x : {-.53f,-.13f}) glyph(x,0,.065f,.72f);
    for(float y : {-.33f,.33f}){
        glyph(-.33f,y,.42f,.065f);
        glyph(.33f,y,.46f,.065f);
    }
    glyph(.33f,0,.46f,.065f);
    glyph(.53f,.16f,.065f,.34f);
    glyph(.13f,-.16f,.065f,.34f);

    const float divider = filterEntranceZ;
    box({0.35f, 1.8f, divider}, {2.5f, 3.6f, 0.24f}, frame);
    box({6.04f, 1.8f, divider}, {2.48f, 3.6f, 0.24f}, frame);
    box({3.20f, 3.03f, divider}, {3.20f, 1.14f, 0.24f}, frame);
    box({1.69f, 1.64f, divider}, {0.18f, 1.65f, 0.26f}, frame);
    box({3.28f, 1.23f, divider}, {0.20f, 2.46f, 0.26f}, frame);
    box({2.48f, 0.46f, divider}, {1.40f, 0.92f, 0.26f}, cladding);
    box({2.48f, 0.96f, divider}, {1.48f, 0.10f, 0.32f}, metal);
    box({2.48f, 2.43f, divider}, {1.48f, 0.09f, 0.30f}, metal);
    pane({2.48f, 1.69f, divider}, {1.40f, 1.47f, 0.045f}, {{.94f,.94f,.96f},{.60f,.80f,.93f},.12f});
    // Retract into the solid right-hand wall after the last bay lights up.
    const float slide=glm::smoothstep(3.7f,4.5f,setup.powerTime);
    const float doorX=4.09f+1.46f*slide;
    box({doorX,1.23f,divider},{1.42f,2.46f,.12f},dark);
    box({doorX,1.23f,divider+.07f},{1.28f,2.29f,.04f},frame);
    box({doorX-.56f,1.22f,divider+.10f},{.03f,1.96f,.015f},cool,1.4f);
    box({4.09f,2.53f,divider+.14f},{.87f,.04f,.06f},cool,phase(3.7f)*1.5f);

    // The beam crosses the room from left to right so its segments are visible from the entry.
    constexpr float laneZ = -25.15f;
    constexpr float beamY = 1.44f;
    constexpr float mirrorX = 1.37f;
    constexpr float mirrorZ = laneZ - 1.41421356f * mirrorFaceOffset;
    constexpr float filterX = 3.12f;
    constexpr float plateX = 6.55f;
    // The bridge enters a wider gallery, with a glazed west wall and recessed bays.
    constexpr float centerZ=-27.265f;
    box({3.2f,-.12f,centerZ},{16.2f,.24f,13.23f},{.31f,.40f,.46f},0,true);
    box({3.2f,4.91f,centerZ},{16.2f,.22f,13.23f},dark);
    glass({-4.76f,2.4f,centerZ},{.06f,4.8f,13.23f});
    for(int i=0;i<=6;++i)
        box({-4.71f,2.4f,divider-2.18f*i},{.2f,4.8f,.14f},dark);
    for(float y : {.15f,4.65f})
        box({-4.71f,y,centerZ},{.24f,.15f,13.22f},metal);
    box({11.25f,2.4f,centerZ},{.24f,4.8f,13.22f},frame);
    for(float x : {-2.85f,9.26f})
        box({x,2.4f,divider},{4.04f,4.8f,.24f},frame);
    box({3.2f,4.2f,divider},{8.4f,1.2f,.24f},frame);
    box({-.47f,2.4f,finalExitZ},{8.64f,4.8f,.36f},frame);
    box({9.07f,2.4f,finalExitZ},{4.44f,4.8f,.36f},frame);
    box({finalExitX,4.02f,finalExitZ},{3.f,1.56f,.36f},frame);
    for(int i=0;i<5;++i){
        float z=divider-1.37f-2.57f*i;
        box({11.f,2.35f,z},{.31f,4.15f,2.48f},dark).bevel=true;
        box({10.82f,2.3f,z},{.05f,3.65f,.045f},cool,.32f);
        box({3.2f,4.63f,z},{15.9f,.24f,.17f},metal);
    }
    for(float x : {-3.1f,-.3f,2.5f,8.9f}){
        box({x,2.32f,-33.45f},{2.65f,4.27f,.19f},frame).bevel=true;
        for(int j=0;j<5;++j)
            box({x,.64f+.1f*j,-33.33f},{1.9f,.045f,.055f},dark);
        box({x,3.84f,-33.31f},{2.1f,.045f,.07f},cool,1.35f);
    }
    addDoor(scene, finalExitX, finalExitZ, setup.filterDoor);

    box({finalExitX, -0.10f, -34.83f}, {3.20f, 0.20f, 1.90f}, cladding);
    box({finalExitX, 3.28f, -34.75f}, {3.20f, 0.20f, 2.30f}, frame);
    // Open passage to the prism gallery. The sliding gate still blocks entry.
    for (float side : {-1.0f, 1.0f}) {
        box({finalExitX + side * 1.62f, 1.60f, -34.75f}, {0.24f, 3.20f, 2.30f}, frame);
    }
    box({finalExitX, 2.67f, -35.68f}, {1.70f, 0.085f, 0.05f}, cool, 1.1f);

    box({1.25f, 4.37f, -23.13f}, {1.33f, 0.13f, 0.72f}, dark).bevel = true;
    box({1.25f, 4.28f, -23.13f}, {1.18f, 0.05f, 0.58f}, white, 1.35f);
    for (float x : {0.85f, 5.55f}) {
        box({x, 4.46f, -25.35f}, {0.20f, 0.10f, 11.45f}, cool, 0.35f);
    }
    for (float z : {-22.35f, -27.95f}) {
        box({3.2f, 4.58f, z}, {7.90f, 0.18f, 0.12f}, metal);
    }

    constexpr float sourceZ = -22.64f;
    constexpr float sourceX=-2.92f;
    box({sourceX,.51f,sourceZ},{1.06f,1.02f,.96f},dark).bevel=true;
    const auto emitter=scene.boxes.size();
    box({sourceX,1.14f,sourceZ},{.63f,.32f,.6f},metal);
    box({sourceX,beamY,sourceZ},{.9f,.47f,.58f},frame).bevel=true;
    box({sourceX+.46f,beamY,sourceZ},{.04f,.23f,.29f},white,3.f);

    for(auto i=emitter;i<scene.boxes.size();++i) scene.boxes[i].mesh=Mesh::Hidden;
    auto mirrorStation = [&](float x, float z, float yaw, Control id) {
        const auto begin = scene.boxes.size();
        box({x,.43f,z},{.82f,.86f,.83f},frame).bevel=true;
        box({x,.89f,z},{.45f,.16f,.46f},metal).mesh=Mesh::Hidden;
        box({x,1.02f,z},{.31f,.23f,.32f},dark).mesh=Mesh::Hidden;
        addMirrorHead(scene,{x,beamY,z},yaw);
        for(float side : {-1.f,1.f}){
            for(int i=0;i<(id==Control::Relay ? 1 : 2);++i)
                box({x+side*.42f,.68f-i*.13f,z},{.02f,.055f,.44f},cool,1.5f);
        }
        for(auto i=begin;i<scene.boxes.size();++i) scene.boxes[i].control=id;
    };
    mirrorStation(mirrorX+1.41421356f*mirrorFaceOffset,sourceZ,glm::radians(setup.optics[Control::Relay]),Control::Relay);
    mirrorStation(mirrorX,mirrorZ,glm::radians(setup.optics[Control::FilterMirror]),Control::FilterMirror);

    const FilterMaterial filter{vec3(1),transmission(setup.filters),.09f};
    const auto filterPartsStart = scene.boxes.size();
    box({filterX, 0.43f, laneZ}, {0.66f, 0.86f, 1.40f}, frame).bevel = true;
    box({filterX, 0.93f, laneZ}, {0.18f, 0.12f, 1.37f}, metal);
    box({filterX, 1.96f, laneZ}, {0.18f, 0.12f, 1.37f}, metal);
    for (float side : {-1.0f, 1.0f}) {
        box({filterX, beamY, laneZ + side * 0.64f}, {0.18f, 0.97f, 0.12f}, metal);
    }
    addPlates(scene,{filterX,beamY,laneZ},setup.filters,Control::Filter);
    pane({filterX, beamY, laneZ}, {0.05f, 0.93f, 1.17f}, filter);
    box({filterX, 0.60f, laneZ + 0.84f}, {0.54f, 1.20f, 0.46f}, dark).bevel = true;
    for(int channel=0;channel<3;++channel){
        vec3 primary(0);
        primary[channel]=1.f;
        box({filterX-.15f+.15f*channel,.82f,laneZ+1.08f},{.09f,.18f,.036f},primary,.1f+filter.tint[channel]*1.9f);
    }
    box({filterX, 1.13f, laneZ + 1.09f}, {0.44f, 0.15f, 0.07f}, filter.tint, 1.4f);
    for (auto i = filterPartsStart; i < scene.boxes.size(); ++i) {
        scene.boxes[i].control = Control::Filter;
    }

    box({plateX + 0.22f, 0.66f, laneZ}, {0.60f, 1.32f, 1.70f}, dark).bevel = true;
    box({plateX, beamY, laneZ}, {0.20f, 1.30f, 1.75f}, {0.62f, 0.64f, 0.63f}).bevel = true;
    const auto lens = scene.boxes.size();
    box({plateX - 0.12f, beamY, laneZ}, {0.045f, 0.26f, 0.34f}, dark).surface = Surface::Receiver;
    box({plateX - 0.12f, 2.02f, laneZ}, {0.05f, 0.085f, 0.52f}, amber, 1.42f);

    scene.boxes[lens].mesh=Mesh::Hidden;
    furnishAnalysis(scene);
    scene.spectrumStart=scene.beams.size();
    const auto hit = traceBeam(scene, {sourceX+.49f, beamY, sourceZ}, {1,0,0}, white);
    if (hit && hit->boxIndex == lens && hit->normal.x < -0.99f) {
        const BeamSegment& incoming = scene.beams.back();
        const vec3 color = incoming.color;
        scene.filterSpot = BeamSpot{incoming.end, hit->normal, color};
        const vec3 target=white*amberTarget*reflectance*reflectance;
        const auto error=glm::abs(color-target);
        scene.filterReceiverActive = scene.beams.size()-scene.spectrumStart>=6 &&
            color.r>=.76f &&
            error.x<=.066f && error.y<=.066f && error.z<=.066f;
        scene.boxes[lens].color = scene.filterReceiverActive ? color : color * 0.53f;
        scene.boxes[lens].emission = scene.filterReceiverActive ? 1.3f : 0.45f;
    }
    scene.spotLights.push_back({{{exitX, 3.70f, mid}, {0.91f, 0.95f, 1.0f}, 22.f*phase(2.5f), 8.0f},
                                {exitX, 0.28f, mid-.2f}, glm::radians(29.0f), glm::radians(49.0f)});
    scene.spotLights.push_back({{{1.25f, 4.19f, -23.13f}, {.63f,.72f,1.f}, 48.0f, 11.0f},
                                {3.35f, 0.40f, -25.30f}, glm::radians(29.0f), glm::radians(50.0f)});
    scene.lights.insert(scene.lights.end(), {
        {{2.25f, 2.48f, -13.70f}, cool, 2.2f*phase(2.f), 3.7f},
        {{0.85f, 2.88f, -27.73f}, cool, 5.0f, 6.4f},
        {{5.81f, 2.54f, -24.65f}, white, 5.6f, 6.1f},
        {{finalExitX, 1.98f, -30.84f}, cool, 3.6f, 3.1f},
    });
}
