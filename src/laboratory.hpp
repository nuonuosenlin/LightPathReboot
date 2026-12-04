#pragma once

#include "scene.hpp"

class Laboratory {
public:
    Laboratory();

    const Scene& scene() const { return scene_; }
    glm::vec3 eye() const { return eye_; }
    bool exitUnlocked() const { return exitUnlocked_; }
    bool completed() const { return completed_; }
    bool blockerPresent() const { return blockerPresent_; }

    void reset();
    void move(glm::vec3 displacement);
    bool canRotateMirror(glm::vec3 direction) const;
    bool rotateMirror(glm::vec3 direction);
    void toggleBlocker();
    void updateDoor(float seconds);

private:
    Scene scene_;
    glm::vec3 eye_{};
    std::size_t mirrorStep_ = 0;
    float doorOpening_ = 0.0f;
    bool blockerPresent_ = false;
    bool exitUnlocked_ = false;
    bool completed_ = false;

    void refreshScene();
    bool canStandAt(glm::vec3 eye) const;
};
