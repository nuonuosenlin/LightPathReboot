#include "scene.hpp"
#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

namespace {
constexpr glm::vec3 dark{0.055f, 0.08f, 0.10f};
constexpr glm::vec3 cladding{0.30f, 0.34f, 0.37f};
constexpr glm::vec3 metal{0.30f, 0.38f, 0.43f};
constexpr glm::vec3 ice{0.22f, 0.84f, 0.95f};
constexpr glm::vec3 amber{1.0f, 0.57f, 0.19f};
} // namespace

Box lab::testBlocker()
{
    return {{0.34f, 0.86f, -3.1f}, {1.08f, 1.72f, 0.42f}, {0.47f, 0.21f, 0.077f}};
}

glm::vec3 mirrorNormal(float yaw)
{
    return {-glm::cos(yaw), 0, glm::sin(yaw)};
}

void lab::addMirrorHead(Scene& scene, glm::vec3 center, float yaw)
{
    Box backing{center, {0.102f, 0.86f, 1.01f}, dark, yaw};
    backing.bevel = true;
    scene.boxes.push_back(backing);
    constexpr float faceThickness = 0.027f;
    Box mirror{center + mirrorNormal(yaw) * (mirrorFaceOffset - faceThickness * 0.5f),
               {faceThickness, 0.65f, 0.78f}, metal, yaw};
    mirror.surface = Surface::Mirror;
    mirror.roughness = 0.10f;
    mirror.metalness = 0.77f;
    scene.boxes.push_back(mirror);
    for (float offset : {-0.39f, 0.39f}) {
        scene.boxes.push_back({center + glm::vec3(0, offset, 0),
                               {0.13f, 0.048f, 0.93f}, ice, yaw, 0.95f});
    }
}

void lab::addDoor(Scene& scene, float x, float z, const DoorState& door)
{
    const glm::vec3 status = door.unlocked ? ice : amber;
    for (float side : {-1.0f, 1.0f}) {
        scene.boxes.push_back({{x + side * 1.47f, 1.65f, z + 0.28f}, {0.22f, 3.3f, 0.54f}, metal});
        scene.boxes.back().material=Material::Aluminium;
        scene.boxes.push_back({{x + side * 1.51f, 1.50f, z + 0.58f}, {0.065f, 2.53f, 0.065f}, status, 0, 1.6f});
        const float panelX = x + side * (0.68f + 1.38f * door.travel());
        scene.boxes.push_back({{panelX, 1.47f, z}, {1.36f, 2.94f, 0.23f}, dark});
        scene.boxes.push_back({{panelX, 1.47f, z + 0.095f}, {1.27f, 2.76f, 0.08f}, cladding});
        scene.boxes.back().material=Material::Coating;
    }
    // Paired indicator segments follow the moving leaves, outside collision.
    for(int i=0;i<12;++i){
        float offset=(i-5.5f)*.135f;
        float phase=door.opening*6.f-std::abs(i-5.5f);
        float flash=door.unlocked?std::max(0.f,1.f-std::abs(phase)*2.f):0.f;
        scene.details.push_back({{x+offset,3.25f,z+.637f},{.119f,.062f,.012f},
                                 status,0,door.unlocked?(phase>=0?2.1f:.2f)+flash*4.f:.25f});
    }
    scene.boxes.push_back({{x, 3.24f, z + 0.30f}, {3.15f, 0.33f, 0.57f}, metal});
    scene.boxes.push_back({{x, 3.25f, z + 0.61f}, {1.68f, 0.085f, 0.04f}, status, 0, 1.45f});
}

Scene lab::makeScene(const Setup& setup)
{
    using glm::vec3;
    constexpr vec3 frame{0.15f, 0.22f, 0.28f};
    constexpr vec3 floor{0.21f, 0.23f, 0.24f};
    constexpr vec3 white{0.84f, 0.91f, 1.0f};
    constexpr vec3 warmWhite{1.0f, 0.90f, 0.73f};
    const vec3 exitStatus = setup.reflectionDoor.unlocked ? ice : amber;
    const float mirrorYaw = glm::radians(setup.optics[Control::Mirror]);

    Scene scene;
    scene.player = setup.player;
    scene.powerTime = setup.powerTime;
    scene.spotLights.push_back({{{-2.85f, 4.50f, 2.76f}, warmWhite, 45.0f, 15.0f},
                      {0.45f, 0.55f, -1.55f}, glm::radians(30.0f), glm::radians(48.0f)});
    scene.boxes.reserve(600);
    scene.details.reserve(2100);
    auto box = [&](vec3 center, vec3 size, vec3 color, float yaw = 0.0f,
                   float emission = 0.0f, bool tiled = false) -> Box& {
        scene.boxes.push_back({center, size, color, yaw, emission, tiled});
        scene.boxes.back().material=color==metal?Material::Aluminium:color==cladding?Material::Plaster:
                                    color==dark?Material::Polymer:Material::Coating;
        return scene.boxes.back();
    };

    // World uses Y up, with the exit on the negative-Z wall.
    box({0, -0.16f, 0}, {16.3f, 0.32f, 17.3f}, floor, 0, 0, true);
    box({0, 5.17f, 0}, {16.3f, 0.34f, 17.3f}, dark);
    box({0, 2.5f, 8.25f}, {16.3f, 5.0f, 0.3f}, frame);
    for (float side : {-1.0f, 1.0f}) {
        if (side < 0) {
            // The sealed facade remains a physical boundary for players and puzzle rays.
            auto& window = box({-7.94f, 2.5f, 0}, {.06f, 5, 16.4f}, {.21f,.29f,.47f});
            window.material=Material::Glazing;
            window.opacity = .055f;
            window.roughness = .07f;
            for (int i=-3; i<=3; ++i) {
                float z=i*2.68f;
                box({-7.82f,2.5f,z}, {.28f,5,.115f}, dark);
                box({-7.66f,2.5f,z}, {.05f,5,.052f}, metal).metalness=.76f;
            }
            for (float y : {.28f, 4.26f, 4.86f})
                box({-7.8f,y,0}, {.24f,.075f,16.4f}, dark);
            box({-7.79f,.13f,0}, {.39f,.26f,16.4f}, frame);
            box({-7.58f,.24f,0}, {.04f,.023f,16.3f}, warmWhite,0,.83f);
            box({-7.79f,4.73f,0}, {.4f,.54f,16.4f}, dark);
        } else {
            box({side * 8.06f, 2.5f, 0}, {0.30f, 5.0f, 17.0f}, frame);
            box({side * 7.84f, 0.19f, 0}, {0.28f, 0.38f, 16.8f}, dark);
            for (int bay = -2; bay <= 2; ++bay) {
                const float z = bay * 3.2f;
                box({side * 7.85f, 2.52f, z}, {0.19f, 3.7f, 2.94f}, cladding).bevel = true;
                box({side * 7.68f, 3.91f, z}, {0.15f, 0.12f, 2.21f}, white, 0, 0.22f);
            }
        }
        box({side * 5.8f, 4.82f, -0.2f}, {0.36f, 0.34f, 16.0f}, frame);
        box({side * 3.8f, 4.70f, 0}, {0.17f, 0.05f, 11.8f}, white, 0, 0.35f);
    }
    for (float z : {-6.8f, -2.5f, 2.4f, 6.2f}) {
        box({0, 4.90f, z}, {15.7f, 0.24f, 0.24f}, frame);
    }
    box({-2.85f, 4.79f, 2.76f}, {1.22f, 0.28f, 0.77f}, dark);
    box({-2.85f, 4.63f, 2.76f}, {1.04f, 0.065f, 0.59f}, warmWhite, 0, 2.05f);

    // The rear wall pieces leave a real opening in front of the door.
    box({-3.15f, 2.5f, -8.35f}, {9.7f, 5.0f, 0.38f}, frame);
    box({6.35f, 2.5f, -8.35f}, {3.3f, 5.0f, 0.38f}, frame);
    box({3.2f, 4.12f, -8.35f}, {3.0f, 1.76f, 0.38f}, frame);
    for (float x : {-6.15f, -3.65f, -1.15f, 6.35f}) {
        box({x, 2.35f, -8.08f}, {2.30f, 4.06f, 0.27f}, cladding).bevel = true;
        box({x, 3.65f, -7.90f}, {1.65f, 0.07f, 0.05f}, dark);
    }

    // Recessed service rails and a segmented bay number.
    for (float y : {.18f,4.5f})
        box({-3.16f,y,-8.01f},{9.5f,.085f,.14f},dark);
    for (int j=0;j<7;++j)
        box({-3.65f, .7f+j*.058f,-7.935f},{1.43f,.028f,.035f},dark);
    for(float x : {-4.12f,-3.52f,-2.98f})
        box({x,2.48f,-7.927f},{.11f,1.12f,.04f},white,0,.33f);
    for(float y : {1.97f,2.99f})
        box({-3.82f,y,-7.927f},{.6f,.1f,.04f},white,0,.33f);
    addDoor(scene, exitX, -8.30f, setup.reflectionDoor);
    for (int i = 0; i < 9; ++i) {
        box({1.99f + i * 0.30f, 0.015f, -7.21f}, {0.12f, 0.022f, 0.43f}, amber,
            glm::radians(-26.0f), 0.23f);
        scene.boxes.back().blocksMovement = false;
    }

    auto pedestal = [&](float x, float z, vec3 indicator) {
        box({x, 0.055f, z}, {1.76f, 0.11f, 1.56f}, dark).bevel = true;
        box({x, 0.35f, z}, {1.10f, 0.64f, 0.95f}, frame).bevel = true;
        Box& housing = box({x, 0.69f, z}, {1.44f, 0.14f, 1.21f}, metal);
        housing.bevel = true;
        housing.roughness = 0.34f;
        housing.metalness = 0.45f;
        for(float side : {-1.f,1.f}){
            box({x+side*.5f,.36f,z+.48f},{.06f,.52f,.05f},metal).metalness=.72f;
            for(int i=0;i<6;++i)
                box({x+side*.552f,.23f+i*.046f,z},{.018f,.024f,.62f},dark);
        }
        box({x, 0.34f, z + 0.49f}, {0.68f, 0.12f, 0.04f}, indicator, 0, 1.1f);
        return scene.boxes.size() - 1;
    };

    // Beam coordinates coincide with the visible equipment apertures.
    constexpr float opticalY = 1.44f;
    constexpr float laneZ = -0.30f;
    constexpr float mirrorX = 0.40f;
    pedestal(-5.28f, laneZ, amber);
    const auto emitter=scene.boxes.size();
    box({-5.28f, 1.11f, laneZ}, {0.95f, 0.77f, 0.68f}, dark);
    box({-5.09f, opticalY, laneZ}, {0.83f, 0.43f, 0.57f}, metal).bevel = true;
    box({-4.65f, opticalY, laneZ}, {0.06f, 0.24f, 0.35f}, ice, 0, 2.2f);
    box({-5.30f, opticalY + 0.24f, laneZ}, {0.30f, 0.07f, 0.31f}, amber, 0, 0.9f);

    for(auto i=emitter;i<scene.boxes.size();++i) scene.boxes[i].mesh=Mesh::Hidden;
    const auto mirrorBase = scene.boxes.size();
    pedestal(mirrorX, laneZ, ice);
    box({mirrorX, 0.94f, laneZ}, {0.42f, 0.39f, 0.42f}, dark);
    scene.boxes.back().mesh=Mesh::Hidden;
    addMirrorHead(scene, {mirrorX, opticalY, laneZ}, mirrorYaw);
    for (std::size_t i = mirrorBase; i < scene.boxes.size(); ++i) {
        scene.boxes[i].control = Control::Mirror;
    }

    constexpr float receiverZ = -6.36f;
    const float lensX=mirrorX-1.41421356f*mirrorFaceOffset;
    const auto receiverIndicator = pedestal(lensX, receiverZ, amber);
    box({lensX, 1.11f, receiverZ}, {0.71f, 0.75f, 0.74f}, frame);
    box({lensX, opticalY, receiverZ + 0.31f}, {0.94f, 0.60f, 0.34f}, metal).bevel = true;
    box({lensX, opticalY, receiverZ + 0.50f}, {0.71f, 0.39f, 0.06f}, dark).mesh=Mesh::Hidden;
    box({lensX, opticalY, receiverZ + 0.54f}, {0.33f, 0.23f, 0.04f}, amber, 0, 0.55f);
    const auto receiverLens = scene.boxes.size() - 1;
    scene.boxes[receiverLens].mesh=Mesh::Hidden;
    scene.boxes[receiverLens].surface = Surface::Receiver;

    for (float x : {-6.1f, -4.2f, 5.6f}) {
        box({x, 0.39f, -5.0f}, {1.26f, 0.78f, 1.09f}, dark);
        box({x, 0.79f, -5.0f}, {1.28f, 0.12f, 1.11f}, frame);
        box({x, 0.57f, -4.44f}, {0.86f, 0.07f, 0.035f}, amber, 0, 0.75f);
    }

    furnishLab(scene);
    if (setup.blockerPresent) {
        scene.boxes.push_back(testBlocker());
    }
    const auto hit = traceBeam(scene, {-4.61f, opticalY, laneZ}, {1, 0, 0}, ice);
    scene.receiverActive = hit && hit->boxIndex == receiverLens && hit->normal.z > 0.99f;
    // A dashed normal provides a geometric reference without adding ray blockers.
    scene.incidenceAngle=glm::degrees(std::acos(-mirrorNormal(mirrorYaw).x));
    if(scene.beams.size()>1){
        auto& reflected=scene.beams[1];
        auto ray=glm::normalize(reflected.end-reflected.start);
        if(ray.z<-.001f){
            float t=(receiverZ+.56f-reflected.start.z)/ray.z;
            auto point=reflected.start+t*ray;
            if(glm::distance(reflected.start,reflected.end)+.55f>=t)
                scene.alignment=std::clamp(1.f-std::abs(point.x-lensX)/3.f,0.f,1.f);
        }
        if(setup.showNormal){
            for(int i=0;i<11;++i){
                vec3 p=reflected.start+mirrorNormal(mirrorYaw)*(.18f+i*.19f);
                scene.details.push_back({p,{.109f,.025f,.025f},amber,mirrorYaw,1.65f});
            }
        }
    }
    for(int j=0;j<9;++j){
        bool lit=scene.alignment>=(j+1)/10.f;
        scene.details.push_back({{lensX+(j-4)*.105f,2.05f,receiverZ+.4f},
            {.077f,.064f,.07f},lit?ice:frame,0,lit?1.7f:.04f});
    }
    for(int j=0;j<11;++j){
        float t=j*.09f;
        scene.details.push_back({{4.38f-3.84f*t,.009f,6.5f-5.12f*t},
            {.067f,.013f,.27f},ice,.644f,setup.reflectionDoor.unlocked?.05f:1.2f});
    }
    const vec3 receiverStatus = scene.receiverActive ? ice : amber;
    scene.boxes[receiverIndicator].color = receiverStatus;
    scene.boxes[receiverLens].color = receiverStatus;
    scene.boxes[receiverLens].emission = scene.receiverActive ? 2.4f : 0.55f;

    scene.lights = {
        {{-6.7f, 3.85f, -1.22f}, vec3(.52f,.61f,1), 4.0f, 7.0f},
        {{5.1f, 3.95f, 2.8f}, vec3(.56f,.7f,1), 6.0f, 7.0f},
        {{-4.61f, opticalY + 0.10f, laneZ}, ice, 0.38f, 1.2f},
        {{mirrorX - 0.24f, opticalY + 0.20f, laneZ - 0.12f}, ice, scene.beams.size() > 1 ? 0.39f : 0.04f, 1.5f},
        {{mirrorX, 1.60f, receiverZ + 0.72f}, receiverStatus, scene.receiverActive ? 0.94f : 0.06f, 1.6f},
        {{exitX, 2.45f, -7.52f}, exitStatus, setup.reflectionDoor.unlocked ? 0.52f : 0.22f, 2.3f},
    };
    // Flush guide segments carry power from the receiver to the first gate.
    for (int i=0; i<14; ++i) {
        const float t = std::clamp((setup.powerTime - .06f*i)*12.f, 0.f, 1.f);
        const vec3 center = i<10 ? vec3(1.4f+.2f*i,.005f,-6.36f)
                                 : vec3(exitX,.005f,-6.36f-.2f*(i-9));
        auto& strip = box(center,i<10 ? vec3(.18f,.009f,.046f) : vec3(.046f,.009f,.18f),
                          ice*(.08f+.92f*t),0,2.6f*t);
        strip.blocksMovement=false;
    }
    appendFilterRoom(scene, setup);
    instrumentDetails(scene);
    scene.prismStart=scene.beams.size();
    if(setup.filterDoor.unlocked) appendPrismRoom(scene,setup);
    scene.coreStart=scene.beams.size();
    if(setup.prismDoor.unlocked) appendCoreRoom(scene,setup);
    buildStructure(scene,setup);
    return scene;
}
