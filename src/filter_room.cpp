#include "scene.hpp"

#include <glm/trigonometric.hpp>

namespace {

constexpr glm::vec3 frame{0.15f, 0.22f, 0.28f};
constexpr glm::vec3 cladding{0.32f, 0.35f, 0.38f};
constexpr glm::vec3 metal{0.34f, 0.42f, 0.48f};
constexpr glm::vec3 dark{0.055f, 0.08f, 0.10f};
constexpr glm::vec3 cool{0.45f, 0.76f, 0.96f};
constexpr glm::vec3 amber{1.0f, 0.48f, 0.11f};
constexpr glm::vec3 white{1.0f, 0.99f, 0.97f};

struct FilterMaterial {
    glm::vec3 transmission;
    glm::vec3 tint;
    float opacity;
};

FilterMaterial materialFor(FilterColor color)
{
    switch (color) {
    case FilterColor::Amber:
        return {amber, {0.98f, 0.55f, 0.12f}, 0.27f};
    case FilterColor::Blue:
        return {{0.10f, 0.40f, 0.94f}, {0.15f, 0.43f, 0.99f}, 0.27f};
    default:
        return {{0.94f, 0.94f, 0.96f}, {0.60f, 0.80f, 0.93f}, 0.12f};
    }
}

} // namespace

void lab::appendFilterRoom(Scene& scene, const Setup& setup)
{
    using glm::vec3;
    auto box = [&](vec3 center, vec3 size, vec3 color, float emission = 0.0f, bool tiled = false) -> Box& {
        scene.boxes.push_back({center, size, color, 0, emission, tiled});
        return scene.boxes.back();
    };
    auto pane = [&](vec3 center, vec3 size, FilterMaterial material) {
        Box& glass = box(center, size, material.tint, 0.24f);
        glass.surface = Surface::Glass;
        glass.opacity = material.opacity;
        glass.transmission = material.transmission;
        glass.roughness = 0.17f;
    };

    // The corridor ends at a glazed observation bay and a separate walk-through opening.
    box({exitX, -0.11f, -11.65f}, {3.2f, 0.22f, 6.0f}, cladding, 0, true);
    box({exitX, 3.29f, -11.43f}, {3.4f, 0.18f, 6.55f}, frame);
    box({exitX, 3.12f, -11.30f}, {1.10f, 0.09f, 0.60f}, white, 1.24f).bevel = true;
    for (float side : {-1.0f, 1.0f}) {
        box({exitX + side * 1.70f, 1.61f, -11.43f}, {0.20f, 3.22f, 6.55f}, frame);
        box({exitX + side * 1.56f, 0.27f, -11.43f}, {0.10f, 0.54f, 6.55f}, dark);
        box({exitX + side * 1.54f, 2.49f, -11.38f}, {0.08f, 0.06f, 5.15f}, cool, 0.33f);
    }

    const float divider = filterEntranceZ;
    box({0.35f, 1.8f, divider}, {2.5f, 3.6f, 0.24f}, frame);
    box({6.04f, 1.8f, divider}, {2.48f, 3.6f, 0.24f}, frame);
    box({3.20f, 3.03f, divider}, {3.20f, 1.14f, 0.24f}, frame);
    box({1.69f, 1.64f, divider}, {0.18f, 1.65f, 0.26f}, frame);
    box({3.28f, 1.23f, divider}, {0.20f, 2.46f, 0.26f}, frame);
    box({2.48f, 0.46f, divider}, {1.40f, 0.92f, 0.26f}, cladding);
    box({2.48f, 0.96f, divider}, {1.48f, 0.10f, 0.32f}, metal);
    box({2.48f, 2.43f, divider}, {1.48f, 0.09f, 0.30f}, metal);
    pane({2.48f, 1.69f, divider}, {1.40f, 1.47f, 0.045f}, materialFor(FilterColor::Clear));
    box({4.04f, 2.62f, divider + 0.14f}, {0.87f, 0.07f, 0.06f}, cool, 1.5f);

    // The beam crosses the room from left to right so its segments are visible from the entry.
    constexpr float laneZ = -19.15f;
    constexpr float beamY = 1.44f;
    constexpr float mirrorX = 1.37f;
    constexpr float mirrorZ = laneZ - 1.41421356f * mirrorFaceOffset;
    constexpr float filterX = 3.12f;
    constexpr float plateX = 6.55f;
    box({3.20f, -0.12f, -19.265f}, {8.20f, 0.24f, 9.23f}, cladding, 0, true);
    box({3.20f, 3.71f, -19.24f}, {8.20f, 0.22f, 9.22f}, dark);
    box({-0.85f, 1.80f, -19.24f}, {0.24f, 3.60f, 9.22f}, frame);
    box({7.25f, 1.80f, -19.24f}, {0.24f, 3.60f, 9.22f}, frame);
    box({1.53f, 1.80f, finalExitZ}, {4.64f, 3.60f, 0.36f}, frame);
    box({7.07f, 1.80f, finalExitZ}, {0.44f, 3.60f, 0.36f}, frame);
    box({finalExitX, 3.42f, finalExitZ}, {3.00f, 0.36f, 0.36f}, frame);
    addDoor(scene, finalExitX, finalExitZ, setup.filterDoor);

    box({finalExitX, -0.10f, -24.83f}, {3.20f, 0.20f, 1.90f}, cladding);
    box({finalExitX, 3.28f, -24.75f}, {3.20f, 0.20f, 2.30f}, frame);
    box({finalExitX, 1.62f, -25.82f}, {3.40f, 3.24f, 0.24f}, frame);
    for (float side : {-1.0f, 1.0f}) {
        box({finalExitX + side * 1.62f, 1.60f, -24.75f}, {0.24f, 3.20f, 2.30f}, frame);
    }
    box({finalExitX, 2.67f, -25.68f}, {1.70f, 0.085f, 0.05f}, cool, 1.1f);

    box({1.25f, 3.47f, -17.13f}, {1.33f, 0.13f, 0.72f}, dark).bevel = true;
    box({1.25f, 3.38f, -17.13f}, {1.18f, 0.05f, 0.58f}, white, 1.35f);
    for (float x : {0.85f, 5.55f}) {
        box({x, 3.50f, -19.35f}, {0.20f, 0.10f, 6.45f}, cool, 0.35f);
    }
    for (float z : {-16.35f, -21.95f}) {
        box({3.2f, 2.98f, z}, {7.90f, 0.18f, 0.12f}, metal);
    }

    constexpr float sourceZ = -16.64f;
    box({mirrorX, 0.47f, sourceZ}, {0.91f, 0.94f, 0.90f}, dark).bevel = true;
    box({mirrorX, 1.16f, sourceZ}, {0.62f, 0.49f, 0.63f}, metal).bevel = true;
    box({mirrorX, beamY, sourceZ}, {0.51f, 0.37f, 0.71f}, cladding).bevel = true;
    box({mirrorX, beamY, sourceZ - 0.38f}, {0.25f, 0.23f, 0.055f}, white, 2.15f);

    const auto mirrorPartsStart = scene.boxes.size();
    box({mirrorX, 0.43f, mirrorZ}, {0.82f, 0.86f, 0.83f}, frame).bevel = true;
    box({mirrorX, 0.89f, mirrorZ}, {0.45f, 0.16f, 0.46f}, metal);
    box({mirrorX, 1.02f, mirrorZ}, {0.31f, 0.23f, 0.32f}, dark);
    addMirrorHead(scene, {mirrorX, beamY, mirrorZ}, setup.filterMirrorYaw);
    box({mirrorX, 0.73f, mirrorZ + 0.43f}, {0.43f, 0.105f, 0.034f}, cool, 1.28f);
    for (auto i = mirrorPartsStart; i < scene.boxes.size(); ++i) {
        scene.boxes[i].control = Control::FilterMirror;
    }

    const auto filter = materialFor(setup.filterColor);
    const auto filterPartsStart = scene.boxes.size();
    box({filterX, 0.43f, laneZ}, {0.66f, 0.86f, 1.40f}, frame).bevel = true;
    box({filterX, 0.93f, laneZ}, {0.18f, 0.12f, 1.37f}, metal);
    box({filterX, 1.96f, laneZ}, {0.18f, 0.12f, 1.37f}, metal);
    for (float side : {-1.0f, 1.0f}) {
        box({filterX, beamY, laneZ + side * 0.64f}, {0.18f, 0.97f, 0.12f}, metal);
    }
    pane({filterX, beamY, laneZ}, {0.05f, 0.93f, 1.17f}, filter);
    box({filterX, 0.60f, laneZ + 0.84f}, {0.54f, 1.20f, 0.46f}, dark).bevel = true;
    box({filterX, 1.13f, laneZ + 1.09f}, {0.44f, 0.15f, 0.07f}, filter.tint, 1.4f);
    for (auto i = filterPartsStart; i < scene.boxes.size(); ++i) {
        scene.boxes[i].control = Control::Filter;
    }

    box({plateX + 0.22f, 0.66f, laneZ}, {0.60f, 1.32f, 1.70f}, dark).bevel = true;
    box({plateX, beamY, laneZ}, {0.20f, 1.30f, 1.75f}, {0.62f, 0.64f, 0.63f}).bevel = true;
    const auto lens = scene.boxes.size();
    box({plateX - 0.12f, beamY, laneZ}, {0.045f, 0.26f, 0.34f}, dark).surface = Surface::Receiver;
    box({plateX - 0.12f, 2.02f, laneZ}, {0.05f, 0.085f, 0.52f}, amber, 1.42f);

    const auto hit = traceBeam(scene, {mirrorX, beamY, sourceZ - 0.413f}, {0, 0, -1}, white);
    if (hit && hit->boxIndex == lens && hit->normal.x < -0.99f) {
        const BeamSegment& incoming = scene.beams.back();
        const vec3 color = incoming.color;
        scene.filterSpot = BeamSpot{incoming.end, hit->normal, color};
        scene.filterReceiverActive = color.r > 0.65f && color.g > 0.26f &&
                                     color.g < color.r * 0.72f && color.b < color.g * 0.55f;
        scene.boxes[lens].color = scene.filterReceiverActive ? color : color * 0.53f;
        scene.boxes[lens].emission = scene.filterReceiverActive ? 1.3f : 0.45f;
    }
    scene.spotLights.push_back({{{exitX, 3.04f, -11.30f}, {0.91f, 0.95f, 1.0f}, 62.0f, 7.0f},
                                {exitX, 0.28f, -12.1f}, glm::radians(29.0f), glm::radians(49.0f)});
    scene.spotLights.push_back({{{1.25f, 3.30f, -17.13f}, {1.0f, 0.91f, 0.77f}, 129.0f, 11.0f},
                                {3.35f, 0.40f, -19.30f}, glm::radians(29.0f), glm::radians(50.0f)});
    scene.lights.insert(scene.lights.end(), {
        {{2.25f, 2.48f, -13.70f}, cool, 2.2f, 3.7f},
        {{0.85f, 2.88f, -21.73f}, cool, 5.0f, 6.4f},
        {{5.81f, 2.54f, -18.65f}, white, 5.6f, 6.1f},
        {{finalExitX, 1.98f, -24.84f}, cool, 3.6f, 3.1f},
    });
}
