#include "laboratory.hpp"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <array>
#include <cmath>

namespace {
constexpr std::array<float, 4> mirrorAngles = {lab::solutionAngleDefault, -30.0f, lab::solutionAngleDegrees, -60.0f};
constexpr std::array<float, 4> filterMirrorAngles = {
    lab::filterMirrorDefaultDegrees, 125.0f, lab::filterMirrorSolutionDegrees, 145.0f,
};
}

Laboratory::Laboratory()
{
    reset();
}

void Laboratory::reset()
{
    eye_ = {4.4f, lab::eyeHeight, 6.95f};
    heading_ = glm::radians(41.0f);
    setup_ = {};
    mirrorStep_ = 0;
    relayStep_ = 0;
    filterMirrorStep_ = 0;
    completed_ = false;
    refreshScene();
}

void Laboratory::refreshScene()
{
    setup_.player = PlayerPose{eye_, heading_};
    setup_.mirrorYaw = glm::radians(mirrorAngles[mirrorStep_]);
    setup_.relayYaw = glm::radians(mirrorAngles[relayStep_]);
    setup_.filterMirrorYaw = glm::radians(filterMirrorAngles[filterMirrorStep_]);
    scene_ = lab::makeScene(setup_);
    const bool firstUnlocked = reflectionUnlocked() || scene_.receiverActive;
    const bool finalUnlocked = filterUnlocked() || (firstUnlocked && scene_.filterReceiverActive);
    if (firstUnlocked != reflectionUnlocked() || finalUnlocked != filterUnlocked()) {
        setup_.reflectionDoor.unlocked = firstUnlocked;
        setup_.filterDoor.unlocked = finalUnlocked;
        scene_ = lab::makeScene(setup_);
    }
}

Area Laboratory::area() const
{
    if (eye_.z < lab::filterEntranceZ) {
        return Area::Filter;
    }
    return eye_.z < -8.36f ? Area::Observation : Area::Reflection;
}

bool Laboratory::canStandAt(glm::vec3 eye) const
{
    return std::none_of(scene_.boxes.begin(), scene_.boxes.end(),
                        [eye](const Box& box) { return playerOverlaps(box, eye); });
}

void Laboratory::move(glm::vec3 displacement, float heading)
{
    displacement.y = 0.0f;
    const float length = glm::length(displacement);
    const bool rotated = heading_ != heading;
    heading_ = heading;
    if (length == 0.0f) {
        if (rotated) {
            refreshScene();
        }
        return;
    }
    // Short steps keep thin walls solid, and resolving each axis lets the player slide along them.
    const glm::vec3 previousEye = eye_;
    const int steps = static_cast<int>(std::ceil(length / 0.12f));
    const glm::vec3 step = displacement / static_cast<float>(steps);
    for (int i = 0; i < steps; ++i) {
        const glm::vec3 nextX = eye_ + glm::vec3(step.x, 0, 0);
        if (canStandAt(nextX)) {
            eye_ = nextX;
        }
        const glm::vec3 nextZ = eye_ + glm::vec3(0, 0, step.z);
        if (canStandAt(nextZ)) {
            eye_ = nextZ;
        }
    }
    if (eye_ != previousEye || rotated) {
        refreshScene();
    }
    if (filterUnlocked() && eye_.z < lab::finalExitZ - 1.0f && std::abs(eye_.x - lab::finalExitX) < 1.36f) {
        completed_ = true;
    }
}

Control Laboratory::aimedControl(glm::vec3 direction) const
{
    constexpr float reach = 2.6f;
    const auto hit = castRay(scene_.boxes, eye_, direction, reach);
    return hit ? scene_.boxes[hit->boxIndex].control : Control::None;
}

bool Laboratory::interact(glm::vec3 direction)
{
    switch (aimedControl(direction)) {
    case Control::Mirror:
        mirrorStep_ = (mirrorStep_ + 1) % mirrorAngles.size();
        break;
    case Control::Relay:
        relayStep_ = (relayStep_ + 1) % mirrorAngles.size();
        break;
    case Control::FilterMirror:
        filterMirrorStep_ = (filterMirrorStep_ + 1) % filterMirrorAngles.size();
        break;

    case Control::None:
        return false;
    }
    refreshScene();
    return true;
}

void Laboratory::setRGB(glm::vec3 rgb)
{
    const auto value = glm::clamp(rgb, glm::vec3(0), glm::vec3(1));
    if (setup_.rgb != value) {
        setup_.rgb = value;
        refreshScene();
    }
}

void Laboratory::toggleBlocker()
{
    if (blockerPresent() || !playerOverlaps(lab::testBlocker(), eye_)) {
        setup_.blockerPresent = !blockerPresent();
        refreshScene();
    }
}

void Laboratory::updateDoors(float seconds)
{
    bool changed = false;
    if (reflectionUnlocked() && setup_.powerTime < lab::sunsetDuration) {
        setup_.powerTime = std::min(lab::sunsetDuration, setup_.powerTime + seconds);
        changed = true;
    }
    for (auto* door : {&setup_.reflectionDoor, &setup_.filterDoor}) {
        if (door->unlocked && door->opening < 1.0f) {
            if (door == &setup_.reflectionDoor)
                door->opening = std::clamp((setup_.powerTime - .85f) * 1.4f, 0.f, 1.f);
            else
                door->opening = std::min(door->opening + seconds * 1.6f, 1.0f);
            changed = true;
        }
    }
    if (changed) {
        refreshScene();
    }
}
