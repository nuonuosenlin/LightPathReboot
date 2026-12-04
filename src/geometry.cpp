#include "scene.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {

glm::vec3 inBoxAxes(glm::vec3 vector, float sine, float cosine)
{
    return {cosine * vector.x - sine * vector.z, vector.y, sine * vector.x + cosine * vector.z};
}

constexpr float rayEpsilon = 0.0001f;

std::optional<RayHit> intersectBox(const Box& box, std::size_t boxIndex,
                                  glm::vec3 origin, glm::vec3 direction)
{
    float sine = glm::sin(box.yaw);
    float cosine = glm::cos(box.yaw);
    const glm::vec3 localOrigin = inBoxAxes(origin - box.center, sine, cosine);
    const glm::vec3 localDir = inBoxAxes(direction, sine, cosine);
    const glm::vec3 halfSize = box.size * 0.5f;
    float enter = -std::numeric_limits<float>::infinity();
    float leave = std::numeric_limits<float>::infinity();
    glm::vec3 enterNormal(0.0f), leaveNormal(0.0f);

    for (int axis = 0; axis < 3; ++axis) {
        if (std::abs(localDir[axis]) < rayEpsilon) {
            if (std::abs(localOrigin[axis]) > halfSize[axis]) {
                return std::nullopt;
            }
            continue;
        }

        float a = (-halfSize[axis] - localOrigin[axis]) / localDir[axis];
        float b = (halfSize[axis] - localOrigin[axis]) / localDir[axis];
        float firstSign = -1.0f;
        if (a > b) {
            std::swap(a, b);
            firstSign = 1.0f;
        }
        if (a > enter) {
            enter = a;
            enterNormal = glm::vec3(0.0f);
            enterNormal[axis] = firstSign;
        }
        if (b < leave) {
            leave = b;
            leaveNormal = glm::vec3(0.0f);
            leaveNormal[axis] = -firstSign;
        }
        if (enter > leave) {
            return std::nullopt;
        }
    }
    if (leave < rayEpsilon) {
        return std::nullopt;
    }
    const bool startsOutside = enter >= rayEpsilon;
    const glm::vec3 normal = startsOutside ? enterNormal : leaveNormal;
    return RayHit{boxIndex, startsOutside ? enter : leave, inBoxAxes(normal, -sine, cosine)};
}

} // namespace

std::optional<RayHit> castRay(const std::vector<Box>& boxes, glm::vec3 origin,
                             glm::vec3 direction, float maxDistance)
{
    std::optional<RayHit> nearest;
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        const auto hit = intersectBox(boxes[i], i, origin, direction);
        if (hit && hit->distance < maxDistance) {
            maxDistance = hit->distance;
            nearest = hit;
        }
    }
    return nearest;
}

bool playerOverlaps(const Box& box, glm::vec3 eye)
{
    constexpr float radius = 0.28f;
    constexpr float playerHeight = 1.78f;
    const float feet = eye.y - lab::eyeHeight;
    const glm::vec3 halfSize = box.size * 0.5f;
    if (!box.blocksMovement || feet >= box.center.y + halfSize.y ||
        feet + playerHeight <= box.center.y - halfSize.y) {
        return false;
    }
    const glm::vec3 local = inBoxAxes(eye - box.center, glm::sin(box.yaw), glm::cos(box.yaw));
    const float dx = std::max(std::abs(local.x) - halfSize.x, 0.0f);
    const float dz = std::max(std::abs(local.z) - halfSize.z, 0.0f);
    return dx * dx + dz * dz < radius * radius;
}
