#pragma once

#include "player.hpp"

#include <glm/vec3.hpp>
#include <cstddef>
#include <optional>
#include <vector>

enum class Surface {
    Opaque,
    Mirror,
    Receiver,
    Glass,
};

enum class Control { None, Mirror, FilterMirror, Filter };
enum class FilterColor { Clear, Blue, Amber };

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
    // Scales the lab's stone mottling and bump. The player is drawn with the same
    // shader as the concrete, so parts must opt out or the face and the hair pick up
    // the slab's grain, which reads as dirt on skin and as a lumpy rock for hair.
    float detail = 1.0f;
};

struct BeamSegment {
    glm::vec3 start;
    glm::vec3 end;
    glm::vec3 color;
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

struct Scene {
    std::vector<Box> boxes;
    std::vector<BeamSegment> beams;
    std::vector<PointLight> lights;
    std::vector<SpotLight> spotLights;
    std::optional<PlayerPose> player;
    std::optional<BeamSpot> filterSpot;
    bool receiverActive = false;
    bool filterReceiverActive = false;
};

struct RayHit {
    std::size_t boxIndex;
    float distance;
    glm::vec3 normal;
};

std::optional<RayHit> castRay(const std::vector<Box>& boxes, glm::vec3 origin,
                              glm::vec3 direction, float maxDistance,
                              std::optional<std::size_t> ignore = std::nullopt);
std::optional<RayHit> traceBeam(Scene& scene, glm::vec3 origin, glm::vec3 direction, glm::vec3 color);
bool playerOverlaps(const Box& box, glm::vec3 eye);
glm::vec3 mirrorNormal(float yaw);

namespace lab {
inline constexpr float exitX = 3.20f;
inline constexpr float filterEntranceZ = -14.65f;
inline constexpr float finalExitX = 5.35f;
inline constexpr float finalExitZ = -23.70f;
inline constexpr float solutionAngleDefault = -15.0f;
inline constexpr float solutionAngleDegrees = -45.0f;
inline constexpr float filterMirrorDefaultDegrees = 115.0f;
inline constexpr float filterMirrorSolutionDegrees = 135.0f;
inline constexpr float mirrorFaceOffset = 0.0735f;

struct DoorState {
    float opening = 0.0f;
    bool unlocked = false;
};

struct Setup {
    float mirrorYaw = 0.0f;
    float filterMirrorYaw = 0.0f;
    DoorState reflectionDoor;
    DoorState filterDoor;
    FilterColor filterColor = FilterColor::Clear;
    bool blockerPresent = false;
    std::optional<PlayerPose> player;
};

Box testBlocker();
void addMirrorHead(Scene& scene, glm::vec3 center, float yaw);
void addDoor(Scene& scene, float x, float z, const DoorState& door);
void appendFilterRoom(Scene& scene, const Setup& setup);
Scene makeScene(const Setup& setup);
} // namespace lab
