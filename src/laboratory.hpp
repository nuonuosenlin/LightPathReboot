#pragma once

#include "scene.hpp"

enum class Area { Reflection, Observation, Filter };

class Laboratory {
public:
    Laboratory();

    const Scene& scene() const { return scene_; }
    glm::vec3 eye() const { return eye_; }
    bool reflectionUnlocked() const { return setup_.reflectionDoor.unlocked; }
    bool filterUnlocked() const { return setup_.filterDoor.unlocked; }
    bool completed() const { return completed_; }
    bool blockerPresent() const { return setup_.blockerPresent; }
    glm::vec3 rgb() const { return setup_.rgb; }
    void setRGB(glm::vec3 rgb);
    Area area() const;

    void reset();
    void move(glm::vec3 displacement, float heading = 0.0f);
    Control aimedControl(glm::vec3 direction) const;
    bool interact(glm::vec3 direction);
    void toggleBlocker();
    void updateDoors(float seconds);

private:
    Scene scene_;
    lab::Setup setup_;
    glm::vec3 eye_{};
    float heading_ = 0.0f;
    std::size_t mirrorStep_ = 0;
    std::size_t relayStep_ = 0;
    std::size_t filterMirrorStep_ = 0;
    bool completed_ = false;

    void refreshScene();
    bool canStandAt(glm::vec3 eye) const;
};
