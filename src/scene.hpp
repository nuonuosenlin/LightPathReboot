#pragma once

#include <glm/vec3.hpp>
#include <cstddef>
#include <optional>
#include <vector>

enum class Surface {
    Opaque,
    Mirror,
    Receiver,
};

struct Box {
    glm::vec3 center;
    glm::vec3 size;
    glm::vec3 color;
    float yaw = 0.0f;
    float emission = 0.0f;
    bool tiled = false;
    Surface surface = Surface::Opaque;
    bool mirrorControl = false;
    bool blocksMovement = true;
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
};

struct SpotLight {
    PointLight source;
    glm::vec3 target;
    float innerAngle;
    float outerAngle;
};

struct Scene {
    std::vector<Box> boxes;
    std::vector<BeamSegment> beams;
    std::vector<PointLight> lights;
    SpotLight keyLight;
    bool receiverActive = false;
};

struct RayHit {
    std::size_t boxIndex;
    float distance;
    glm::vec3 normal;
};

std::optional<RayHit> castRay(const std::vector<Box>& boxes, glm::vec3 origin,
                              glm::vec3 direction, float maxDistance);
bool playerOverlaps(const Box& box, glm::vec3 eye);

namespace lab {
inline constexpr float eyeHeight = 1.62f;
inline constexpr float exitX = 3.20f;
inline constexpr float solutionAngleDegrees = -45.0f;

Box testBlocker();
Scene makeScene(float mirrorYaw, float doorOpening, bool exitUnlocked, bool blockerPresent);
} // namespace lab
