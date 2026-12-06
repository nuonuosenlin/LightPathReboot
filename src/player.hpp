#pragma once

#include <glm/vec3.hpp>
#include <array>

namespace lab {
inline constexpr float eyeHeight = 1.62f;
inline constexpr float playerHeight = 1.78f;
inline constexpr float playerRadius = 0.28f;
}

struct PlayerPose {
    glm::vec3 eye;
    float yaw = 0.0f;

    glm::vec3 feet() const { return {eye.x, eye.y - lab::eyeHeight, eye.z}; }
};

struct PlayerPart {
    glm::vec3 center;
    glm::vec3 size;
    glm::vec3 color;
    bool lowerBody = false;
};

inline constexpr glm::vec3 suitColor{0.12f, 0.19f, 0.22f};
inline constexpr glm::vec3 bootColor{0.045f, 0.055f, 0.064f};
inline constexpr std::array<PlayerPart, 9> playerParts = {{
    {{0, 1.635f, 0}, {0.215f, 0.29f, 0.211f}, {0.29f, 0.36f, 0.39f}},
    {{0, 1.25f, 0}, {0.46f, 0.60f, 0.28f}, suitColor},
    {{0, 0.88f, 0}, {0.36f, 0.29f, 0.24f}, suitColor},
    {{-0.216f, 1.195f, 0}, {0.12f, 0.57f, 0.14f}, suitColor},
    {{0.216f, 1.195f, 0}, {0.12f, 0.57f, 0.14f}, suitColor},
    {{-0.092f, 0.49f, 0}, {0.166f, 0.86f, 0.174f}, suitColor, true},
    {{0.092f, 0.49f, 0}, {0.166f, 0.86f, 0.174f}, suitColor, true},
    {{-0.092f, 0.08f, -0.055f}, {0.172f, 0.16f, 0.27f}, bootColor, true},
    {{0.092f, 0.08f, -0.055f}, {0.172f, 0.16f, 0.27f}, bootColor, true},
}};
