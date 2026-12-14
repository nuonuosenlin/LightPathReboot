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

std::optional<float> intersectPlayer(const PlayerPose& player, glm::vec3 origin,
                                     glm::vec3 direction, float maxDistance)
{
    const float sine = glm::sin(player.yaw);
    const float cosine = glm::cos(player.yaw);
    const auto localOrigin = inBoxAxes(origin - player.feet(), sine, cosine);
    const auto localDir = inBoxAxes(direction, sine, cosine);
    std::optional<float> nearest;
    for (const auto& part : playerParts) {
        const auto halfSize = part.size * 0.5f;
        const auto offset = localOrigin - part.center;
        if (part.roundedBox) {
            // Slab test against the beveled box the renderer draws for this part.
            float enter = -std::numeric_limits<float>::infinity();
            float leave = std::numeric_limits<float>::infinity();
            for (int axis = 0; axis < 3 && enter <= leave; ++axis) {
                if (std::abs(localDir[axis]) < rayEpsilon) {
                    if (std::abs(offset[axis]) > halfSize[axis]) {
                        enter = 1.0f;
                        leave = 0.0f;
                        break;
                    }
                    continue;
                }
                const float inverse = 1.0f / localDir[axis];
                const float near = (-halfSize[axis] - offset[axis]) * inverse;
                const float far = (halfSize[axis] - offset[axis]) * inverse;
                enter = std::max(enter, std::min(near, far));
                leave = std::min(leave, std::max(near, far));
            }
            if (enter > leave || leave < 0.0f) {
                continue;
            }
            const float distance = std::max(enter, 0.0f);
            if (distance < maxDistance) {
                maxDistance = distance;
                nearest = distance;
            }
            continue;
        }
        const auto ellipsoidOffset = 2.0f * (localOrigin - part.center) / part.size;
        const auto ray = 2.0f * localDir / part.size;
        const float a = glm::dot(ray, ray);
        const float b = glm::dot(ellipsoidOffset, ray);
        const float discriminant = b * b - a * (glm::dot(ellipsoidOffset, ellipsoidOffset) - 1.0f);
        if (discriminant < 0.0f) {
            continue;
        }
        const float span = std::sqrt(discriminant);
        const float distance = std::max((-b - span) / a, 0.0f);
        if ((-b + span) / a >= 0.0f && distance < maxDistance) {
            maxDistance = distance;
            nearest = distance;
        }
    }
    return nearest;
}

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
                             glm::vec3 direction, float maxDistance, std::optional<std::size_t> ignore)
{
    std::optional<RayHit> nearest;
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        if (ignore == i) {
            continue;
        }
        const auto hit = intersectBox(boxes[i], i, origin, direction);
        if (hit && hit->distance < maxDistance) {
            maxDistance = hit->distance;
            nearest = hit;
        }
    }
    return nearest;
}

std::optional<RayHit> traceBeam(Scene& scene, glm::vec3 origin, glm::vec3 direction, glm::vec3 color)
{
    constexpr float range = 25.0f;
    glm::vec3 start = origin;
    std::optional<std::size_t> skipGlass;
    bool reflected = false;
    for (int segment = 0; segment < 8; ++segment) {
        const auto hit = castRay(scene.boxes, origin, direction, range, skipGlass);
        const float surfaceDistance = hit ? hit->distance : range;
        if (scene.player) {
            const auto bodyDistance = intersectPlayer(*scene.player, origin, direction, surfaceDistance);
            if (bodyDistance) {
                scene.beams.push_back({start, origin + direction * *bodyDistance, color});
                return std::nullopt;
            }
        }
        const glm::vec3 end = origin + direction * surfaceDistance;
        scene.beams.push_back({start, end, color});
        if (!hit) {
            return std::nullopt;
        }

        const Box& box = scene.boxes[hit->boxIndex];
        skipGlass.reset();
        if (box.surface == Surface::Glass) {
            color *= box.transmission;
            // The pane has visible thickness. Apply its transmission only at the entry face.
            skipGlass = hit->boxIndex;
        } else if (box.surface == Surface::Mirror && !reflected &&
                   glm::dot(hit->normal, mirrorNormal(box.yaw)) > 0.99f) {
            direction = glm::reflect(direction, hit->normal);
            reflected = true;
        } else {
            return hit;
        }
        start = end;
        origin = end + direction * 0.001f;
    }
    return std::nullopt;
}

bool playerOverlaps(const Box& box, glm::vec3 eye)
{
    const float feet = eye.y - lab::eyeHeight;
    const glm::vec3 halfSize = box.size * 0.5f;
    if (!box.blocksMovement || feet >= box.center.y + halfSize.y ||
        feet + lab::playerHeight <= box.center.y - halfSize.y) {
        return false;
    }
    const glm::vec3 local = inBoxAxes(eye - box.center, glm::sin(box.yaw), glm::cos(box.yaw));
    const float dx = std::max(std::abs(local.x) - halfSize.x, 0.0f);
    const float dz = std::max(std::abs(local.z) - halfSize.z, 0.0f);
    return dx * dx + dz * dz < lab::playerRadius * lab::playerRadius;
}
