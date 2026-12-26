#pragma once

#include "player.hpp"
#include "materials.hpp"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <cstddef>
#include <array>
#include <optional>
#include <vector>

enum class Surface {
    Opaque,
    Mirror,
    Receiver,
    Glass,
};

enum class Control { None, Mirror, Relay, FilterMirror, Filter, Prism, Slit, Guide, Red, RedRelay, GreenPrism, GreenSlit, Green, Blue, BlueFilter, Console };
enum class FilterColor { Clear, Blue, Amber };

enum class Mesh { Cube, Cylinder, Ring, ThinRing, Sphere, Prism, Guide, Hidden };
enum class Axis { Y, X, Z };

struct Box {
    glm::vec3 center;
    glm::vec3 size;
    glm::vec3 color;
    float yaw = 0.0f;
    float emission = 0.0f;
    bool tiled = false;
    Surface surface = Surface::Opaque;
    Control control = Control::None;
    bool blocksMovement = true;
    float opacity = 1.0f;
    glm::vec3 transmission{1.0f};
    bool bevel = false;
    float roughness = 0.62f;
    float metalness = 0.0f;
    Mesh mesh = Mesh::Cube;
    Axis axis = Axis::Y;
    bool pulse = false;
    Material material=Material::Plain;
};

namespace lab {
inline constexpr int firstNm=380, lastNm=780, stepNm=2;
inline constexpr int wavelengthCount=(lastNm-firstNm)/stepNm+1;
inline constexpr int targetNm=540;
inline constexpr int halfBandNm=6;
float glassIndex(float nm);
glm::vec3 spectralColor(float nm);
}

struct BeamSegment {
    glm::vec3 start;
    glm::vec3 end;
    glm::vec3 color;
    int nm=0; // zero denotes a conventional broadband segment
    bool inGlass=false;
    float divergence=0;
    bool selected=false;
    bool totalReflection=false; // at the end of this internal segment
};

struct PointLight {
    glm::vec3 position;
    glm::vec3 color;
    float strength;
    float range = 5.0f;
};

struct SpotLight {
    PointLight source;
    glm::vec3 target;
    float innerAngle;
    float outerAngle;
};

struct BeamSpot {
    glm::vec3 center;
    glm::vec3 normal;
    glm::vec3 color;
};

struct Spectrum {
    int internalReflections=0, dispersed=0;
    int selectedMin=0, selectedMax=0, selectedHits=0, guidedHits=0, receivedHits=0;
    int alignedHits=0;
    bool split() const { return dispersed==lab::wavelengthCount; }
    bool selected() const { return selectedHits>=5; }
    bool prismActive() const { return split() && receivedHits>=5; }
};

// Opaque, axis-aligned architectural components. The w channels pack material
// properties for the instanced draw. A negative finish marks a floor panel.
struct Component {
    glm::vec4 centerMetal, sizeRoughness, colorFinish;
    float material;
};
struct Scene : Spectrum {
    std::vector<Component> structure;
    bool playerInBeam=false;
    float powerTime = 0;
    std::vector<Box> boxes;
    // Render-only hardware. Never queried by castRay, interactions or movement.
    std::vector<Box> details;
    std::vector<BeamSegment> beams;
    std::vector<PointLight> lights;
    std::vector<SpotLight> spotLights;
    std::optional<PlayerPose> player;
    std::optional<BeamSpot> filterSpot;
    std::size_t spectrumStart = 0;
    std::size_t prismStart = 0;
    std::size_t coreStart=0;
    glm::ivec3 power{5,3,1};
    glm::vec3 mix{0};
    Spectrum green;
    bool redRelay=false, blueArrived=false;
    float alignment=0, incidenceAngle=0, criticalAngle=0, guideIncidence=0;
    bool guideEntered=false;
    float charge=0, reboot=0;
    bool connected() const { return mix.r>0 && mix.g>0 && mix.b>0; }
    bool white() const {
        return mix.r>=.68f && mix.g>=.68f && mix.b>=.68f &&
               mix.r<=.86f && mix.g<=.86f && mix.b<=.86f;
    }
    bool receiverActive = false;
    bool relayHit=false;
    bool filterReceiverActive = false;
};

struct RayHit {
    std::size_t boxIndex;
    float distance;
    glm::vec3 normal;
};

std::optional<float> intersectPlayer(const PlayerPose&, glm::vec3, glm::vec3, float);
std::optional<RayHit> castRay(const std::vector<Box>& boxes, glm::vec3 origin,
                              glm::vec3 direction, float maxDistance,
                              std::optional<std::size_t> ignore = std::nullopt);
std::optional<RayHit> traceBeam(Scene& scene, glm::vec3 origin, glm::vec3 direction, glm::vec3 color);
bool playerOverlaps(const Box& box, glm::vec3 eye);
glm::vec3 mirrorNormal(float yaw);

namespace lab {
inline constexpr float sunsetDuration = 32.f;
inline constexpr float exitX = 3.20f;
inline constexpr float filterEntranceZ = -20.65f;
inline constexpr float finalExitX = 5.35f;
inline constexpr float finalExitZ = -33.70f;
inline constexpr float prismExitX=.7f, prismExitZ=-51.25f;
inline constexpr glm::vec3 prismCenter{0,1.44f,-41.f};
inline constexpr float prismRadius=.43f; // inradius
inline constexpr float guideHalf=.56f;
inline constexpr glm::vec3 guideCorners[]={{-guideHalf,0,-guideHalf},{-guideHalf,0,guideHalf},{guideHalf,0,-guideHalf}};
inline constexpr glm::vec3 barrierCenter{3.42f,1.24f,-47.65f};
inline constexpr glm::vec3 barrierSize{2.17f,2.48f,.84f};
inline constexpr glm::vec3 amberTarget{1.f,.48f,.11f};
inline constexpr float reflectance = .90f;
inline constexpr float solutionAngleDefault = -15.0f;
inline constexpr float solutionAngleDegrees = -45.0f;
inline constexpr float filterMirrorDefaultDegrees = 115.0f;
inline constexpr float filterMirrorSolutionDegrees = 135.0f;
inline constexpr float mirrorFaceOffset = 0.0735f;

struct DoorState {
    float opening = 0.0f;
    bool unlocked = false;
    float travel() const { return opening*opening*(3.f-2.f*opening); }
};

inline constexpr glm::vec3 reactor{3.2f,1.44f,-61.7f};
// Public dial units are degrees, except for the translating carriage (mm).
// Convert to radians and metres only when building the optical geometry.
struct Dial {
    const char* name;
    float low, high, initial, tick, fine;
};
inline constexpr Dial dial(Control c) {
    switch(c){
    case Control::Mirror: return {"MIRROR", -75,-5,solutionAngleDefault,5,.1f};
    case Control::Relay: return {"RELAY 01",-75,-5,solutionAngleDefault,5,.1f};
    case Control::FilterMirror: return {"RELAY 02",100,165,filterMirrorDefaultDegrees,5,.1f};
    case Control::Prism: return {"DISPERSION",18,52,20,5,.1f};
    case Control::Slit: return {"SLIT",-1200,900,-1030,50,1};
    case Control::Guide: return {"TIR GUIDE",-22,22,-16,5,.1f};
    case Control::Red: return {"RED MIRROR",-165,-105,-147,5,.1f};
    case Control::RedRelay: return {"RED RELAY",105,165,115,5,.1f};
    case Control::GreenPrism: return {"GREEN PRISM",18,52,30,5,.1f};
    case Control::GreenSlit: return {"GREEN SLIT",-730,730,480,50,1};
    case Control::Green: return {"GREEN GUIDE",-22,22,12,5,.1f};
    case Control::Blue: return {"BLUE MIRROR",-85,-15,-81,5,.1f};
    default: return {nullptr,0,0,0,0,0};
    }
}
struct Optics {
    std::array<float,int(Control::Console)> values{};
    Optics(){
        for(int i=0;i<int(values.size());++i) values[i]=dial(Control(i)).initial;
    }
    float& operator[](Control c){ return values.at(int(c)); }
    float operator[](Control c) const { return values.at(int(c)); }
};
struct FilterPlate { const char* name; glm::vec3 pass; };
inline constexpr std::array<FilterPlate,5> plates{{
    {"GOLD",{1,.8f,.22f}}, {"CYAN",{.12f,.72f,1}}, {"ROSE",{1,.60f,.5f}},
    {"VIOLET",{.32f,.07f,.90f}}, {"SMOKE",{.42f,.42f,.42f}}
}};
using Rack=unsigned;
inline constexpr Rack amberPair=5, bluePair=10;
inline glm::vec3 transmission(Rack mask){
    glm::vec3 result(1);
    for(unsigned i=0;i<plates.size();++i)
        if(mask&(1u<<i)) result*=plates[i].pass;
    return result;
}
struct Setup {
    Optics optics;
    glm::ivec3 power{5,3,1};
    float charge=0, reboot=0;
    float powerTime = 0;
    DoorState reflectionDoor;
    DoorState filterDoor, prismDoor;
    Rack filters=0, blueFilters=0;
    bool showNormal=false;
    bool blockerPresent = false;
    std::optional<PlayerPose> player;
};

Box testBlocker();
void addMirrorHead(Scene& scene, glm::vec3 center, float yaw);
void addDoor(Scene& scene, float x, float z, const DoorState& door);
void appendFilterRoom(Scene& scene, const Setup& setup);
void addPlates(Scene&,glm::vec3 center,Rack,Control);
void appendGreenBench(Scene&,const Setup&,std::size_t detector);
void furnishLab(Scene&);
void buildStructure(Scene&,const Setup&);
void furnishAnalysis(Scene&);
void darkroom(Scene&);
void reactorHall(Scene&,float);
void appendCoreRoom(Scene&, const Setup&);
void appendPrismRoom(Scene&, const Setup&);
glm::vec3 prismNormal(int face, float yaw);
void instrumentDetails(Scene& scene);
Scene makeScene(const Setup& setup);
} // namespace lab
