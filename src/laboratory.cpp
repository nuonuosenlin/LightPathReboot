#include "laboratory.hpp"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <array>
#include <cmath>

namespace {
constexpr std::array<float, 4> mirrorAngles = {-15.0f, -30.0f, lab::solutionAngleDegrees, -60.0f};
}

Laboratory::Laboratory()
{
    reset();
}

void Laboratory::reset()
{
    eye_ = {4.4f, lab::eyeHeight, 6.95f};
    mirrorStep_ = 0;
    doorOpening_ = 0.0f;
    blockerPresent_ = false;
    exitUnlocked_ = false;
    completed_ = false;
    refreshScene();
}

void Laboratory::refreshScene()
{
    const float yaw = glm::radians(mirrorAngles[mirrorStep_]);
    scene_ = lab::makeScene(yaw, doorOpening_, exitUnlocked_, blockerPresent_);
    if (scene_.receiverActive && !exitUnlocked_) {
        exitUnlocked_ = true;
        scene_ = lab::makeScene(yaw, doorOpening_, exitUnlocked_, blockerPresent_);
    }
}

bool Laboratory::canStandAt(glm::vec3 eye) const
{
    return std::none_of(scene_.boxes.begin(), scene_.boxes.end(),
                        [eye](const Box& box) { return playerOverlaps(box, eye); });
}

void Laboratory::move(glm::vec3 displacement)
{
    displacement.y = 0.0f;
    const float length = glm::length(displacement);
    if (length == 0.0f) {
        return;
    }
    // Short steps keep thin walls solid, and resolving each axis lets the player slide along them.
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
    if (exitUnlocked_ && eye_.z < -9.1f && std::abs(eye_.x - lab::exitX) < 1.36f) {
        completed_ = true;
    }
}

bool Laboratory::canRotateMirror(glm::vec3 direction) const
{
    constexpr float reach = 2.6f;
    const auto hit = castRay(scene_.boxes, eye_, direction, reach);
    return hit && scene_.boxes[hit->boxIndex].mirrorControl;
}

bool Laboratory::rotateMirror(glm::vec3 direction)
{
    if (!canRotateMirror(direction)) {
        return false;
    }
    mirrorStep_ = (mirrorStep_ + 1) % mirrorAngles.size();
    refreshScene();
    return true;
}

void Laboratory::toggleBlocker()
{
    if (blockerPresent_ || !playerOverlaps(lab::testBlocker(), eye_)) {
        blockerPresent_ = !blockerPresent_;
        refreshScene();
    }
}

void Laboratory::updateDoor(float seconds)
{
    if (exitUnlocked_ && doorOpening_ < 1.0f) {
        doorOpening_ = std::min(doorOpening_ + seconds * 1.6f, 1.0f);
        refreshScene();
    }
}
