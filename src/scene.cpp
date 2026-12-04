#include "scene.hpp"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

Box lab::testBlocker()
{
    return {{0.34f, 0.86f, -3.1f}, {1.08f, 1.72f, 0.42f}, {0.47f, 0.21f, 0.077f}};
}

Scene lab::makeScene(float mirrorYaw, float doorOpening, bool exitUnlocked, bool blockerPresent)
{
    using glm::vec3;
    constexpr vec3 frame{0.15f, 0.22f, 0.28f};
    constexpr vec3 cladding{0.24f, 0.32f, 0.39f};
    constexpr vec3 floor{0.18f, 0.21f, 0.23f};
    constexpr vec3 dark{0.055f, 0.08f, 0.10f};
    constexpr vec3 metal{0.30f, 0.38f, 0.43f};
    constexpr vec3 ice{0.22f, 0.84f, 0.95f};
    constexpr vec3 white{0.60f, 0.76f, 0.92f};
    constexpr vec3 warmWhite{1.0f, 0.80f, 0.57f};
    constexpr vec3 amber{1.0f, 0.57f, 0.19f};
    const vec3 exitStatus = exitUnlocked ? ice : amber;

    Scene scene;
    scene.keyLight = {{{-2.85f, 4.55f, 2.76f}, warmWhite, 12.5f},
                      {0.45f, 0.55f, -1.55f}, glm::radians(31.0f), glm::radians(45.0f)};
    scene.boxes.reserve(150);
    auto box = [&](vec3 center, vec3 size, vec3 color, float yaw = 0.0f,
                   float emission = 0.0f, bool tiled = false) {
        scene.boxes.push_back({center, size, color, yaw, emission, tiled});
    };

    // World uses Y up, with the exit on the negative-Z wall.
    box({0, -0.16f, 0}, {16.3f, 0.32f, 17.3f}, floor, 0, 0, true);
    box({0, 5.17f, 0}, {16.3f, 0.34f, 17.3f}, dark);
    box({0, 2.5f, 8.25f}, {16.3f, 5.0f, 0.3f}, frame);
    for (float side : {-1.0f, 1.0f}) {
        box({side * 8.06f, 2.5f, 0}, {0.30f, 5.0f, 17.0f}, frame);
        box({side * 7.84f, 0.19f, 0}, {0.28f, 0.38f, 16.8f}, dark);
        for (int bay = -2; bay <= 2; ++bay) {
            const float z = bay * 3.2f;
            box({side * 7.85f, 2.52f, z}, {0.19f, 3.7f, 2.94f}, cladding);
            box({side * 7.68f, 3.91f, z}, {0.15f, 0.12f, 2.21f}, white, 0, 0.58f);
        }
        box({side * 5.8f, 4.82f, -0.2f}, {0.36f, 0.34f, 16.0f}, frame);
        box({side * 3.8f, 4.70f, 0}, {0.17f, 0.05f, 11.8f}, white, 0, 0.68f);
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
        box({x, 2.35f, -8.08f}, {2.30f, 4.06f, 0.27f}, cladding);
        box({x, 3.65f, -7.90f}, {1.65f, 0.07f, 0.05f}, dark);
    }

    box({exitX, -0.08f, -9.395f}, {3.0f, 0.16f, 1.49f}, frame);
    box({exitX, 1.68f, -10.12f}, {3.6f, 3.5f, 0.18f}, dark);
    for (float side : {-1.0f, 1.0f}) {
        box({exitX + side * 1.50f, 1.60f, -9.20f}, {0.20f, 3.20f, 2.0f}, frame);
        box({exitX + side * 1.47f, 1.65f, -8.02f}, {0.22f, 3.3f, 0.54f}, metal);
        box({exitX + side * 1.51f, 1.50f, -7.72f}, {0.065f, 2.53f, 0.065f}, exitStatus, 0, 1.6f);
        const float panelX = exitX + side * (0.68f + 1.38f * doorOpening);
        box({panelX, 1.47f, -8.30f}, {1.36f, 2.94f, 0.23f}, dark);
        box({panelX, 1.47f, -8.205f}, {1.27f, 2.76f, 0.08f}, cladding);
    }
    box({exitX, 3.29f, -9.18f}, {3.0f, 0.18f, 2.0f}, frame);
    box({exitX, 3.24f, -8.0f}, {3.15f, 0.33f, 0.57f}, metal);
    box({exitX, 3.25f, -7.69f}, {1.68f, 0.085f, 0.04f}, exitStatus, 0, 1.45f);
    if (exitUnlocked) {
        box({exitX, 2.57f, -9.74f}, {2.4f, 0.11f, 0.14f}, ice, 0, 1.8f);
    }
    for (int i = 0; i < 9; ++i) {
        box({1.99f + i * 0.30f, 0.015f, -7.21f}, {0.12f, 0.022f, 0.43f}, amber,
            glm::radians(-26.0f), 0.23f);
        scene.boxes.back().blocksMovement = false;
    }

    auto pedestal = [&](float x, float z, vec3 indicator) {
        box({x, 0.055f, z}, {1.76f, 0.11f, 1.56f}, dark);
        box({x, 0.35f, z}, {1.10f, 0.64f, 0.95f}, frame);
        box({x, 0.69f, z}, {1.44f, 0.14f, 1.21f}, metal);
        box({x, 0.34f, z + 0.49f}, {0.68f, 0.12f, 0.04f}, indicator, 0, 1.1f);
        return scene.boxes.size() - 1;
    };

    // Beam coordinates coincide with the visible equipment apertures.
    constexpr float opticalY = 1.44f;
    constexpr float laneZ = -0.30f;
    constexpr float mirrorX = 0.40f;
    pedestal(-5.28f, laneZ, amber);
    box({-5.28f, 1.11f, laneZ}, {0.95f, 0.77f, 0.68f}, dark);
    box({-5.09f, opticalY, laneZ}, {0.83f, 0.43f, 0.57f}, metal);
    box({-4.65f, opticalY, laneZ}, {0.06f, 0.24f, 0.35f}, ice, 0, 2.2f);
    box({-5.30f, opticalY + 0.24f, laneZ}, {0.30f, 0.07f, 0.31f}, amber, 0, 0.9f);

    const auto mirrorBase = scene.boxes.size();
    pedestal(mirrorX, laneZ, ice);
    box({mirrorX, 0.94f, laneZ}, {0.42f, 0.39f, 0.42f}, dark);
    const vec3 mirrorCenter{mirrorX, opticalY, laneZ};
    const vec3 mirrorNormal{-glm::cos(mirrorYaw), 0, glm::sin(mirrorYaw)};
    box(mirrorCenter, {0.102f, 0.86f, 1.01f}, dark, mirrorYaw);
    box(mirrorCenter + mirrorNormal * 0.060f, {0.027f, 0.65f, 0.78f}, metal, mirrorYaw);
    scene.boxes.back().surface = Surface::Mirror;
    for (float offset : {-0.39f, 0.39f}) {
        box({mirrorX, opticalY + offset, laneZ}, {0.13f, 0.048f, 0.93f}, ice, mirrorYaw, 0.95f);
    }
    for (std::size_t i = mirrorBase; i < scene.boxes.size(); ++i) {
        scene.boxes[i].mirrorControl = true;
    }

    constexpr float receiverZ = -6.36f;
    const auto receiverIndicator = pedestal(mirrorX, receiverZ, amber);
    box({mirrorX, 1.11f, receiverZ}, {0.71f, 0.75f, 0.74f}, frame);
    box({mirrorX, opticalY, receiverZ + 0.31f}, {0.94f, 0.60f, 0.34f}, metal);
    box({mirrorX, opticalY, receiverZ + 0.50f}, {0.71f, 0.39f, 0.06f}, dark);
    box({mirrorX, opticalY, receiverZ + 0.54f}, {0.33f, 0.23f, 0.04f}, amber, 0, 0.55f);
    const auto receiverLens = scene.boxes.size() - 1;
    scene.boxes[receiverLens].surface = Surface::Receiver;

    for (float x : {-6.1f, -4.2f, 5.6f}) {
        box({x, 0.39f, -5.0f}, {1.26f, 0.78f, 1.09f}, dark);
        box({x, 0.79f, -5.0f}, {1.28f, 0.12f, 1.11f}, frame);
        box({x, 0.57f, -4.44f}, {0.86f, 0.07f, 0.035f}, amber, 0, 0.75f);
    }

    if (blockerPresent) {
        scene.boxes.push_back(testBlocker());
    }

    constexpr float range = 25.0f;
    vec3 start{-4.61f, opticalY, laneZ};
    vec3 direction{1, 0, 0};
    vec3 rayOrigin = start;
    for (int reflection = 0; reflection <= 1; ++reflection) {
        const auto hit = castRay(scene.boxes, rayOrigin, direction, range);
        const vec3 end = rayOrigin + direction * (hit ? hit->distance : range);
        scene.beams.push_back({start, end, ice});
        if (!hit) {
            break;
        }
        const Surface surface = scene.boxes[hit->boxIndex].surface;
        if (surface == Surface::Receiver && hit->normal.z > 0.99f) {
            scene.receiverActive = true;
            break;
        }
        if (surface != Surface::Mirror || glm::dot(hit->normal, mirrorNormal) < 0.99f) {
            break;
        }
        direction = glm::reflect(direction, hit->normal);
        start = end;
        rayOrigin = end + direction * 0.001f;
    }
    const vec3 receiverStatus = scene.receiverActive ? ice : amber;
    scene.boxes[receiverIndicator].color = receiverStatus;
    scene.boxes[receiverLens].color = receiverStatus;
    scene.boxes[receiverLens].emission = scene.receiverActive ? 2.4f : 0.55f;

    scene.lights = {
        {{-6.7f, 3.85f, -1.22f}, white, 2.7f},
        {{5.1f, 3.95f, 2.8f}, white, 1.45f},
        {{-4.61f, opticalY + 0.10f, laneZ}, ice, 0.53f},
        {{mirrorX - 0.24f, opticalY + 0.20f, laneZ - 0.12f}, ice, scene.beams.size() > 1 ? 0.60f : 0.14f},
        {{mirrorX, 1.60f, receiverZ + 0.72f}, receiverStatus, scene.receiverActive ? 2.1f : 0.20f},
        {{exitX, 2.45f, -7.52f}, exitStatus, exitUnlocked ? 1.05f : 0.43f},
    };
    return scene;
}
