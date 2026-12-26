#pragma once

#include "scene.hpp"

enum class Area { Reflection, Observation, Filter, Prism, Core };

class Laboratory {
public:
    Laboratory();

    const Scene& scene() const { return scene_; }
    glm::vec3 eye() const { return eye_; }
    bool reflectionUnlocked() const { return setup_.reflectionDoor.unlocked; }
    bool filterUnlocked() const { return setup_.filterDoor.unlocked; }
    bool prismUnlocked() const { return setup_.prismDoor.unlocked; }
    const lab::Optics& optics() const { return setup_.optics; }
    Control active() const { return active_; }
    bool snapped() const { return snapped_; }
    bool moving() const { return active_!=Control::None && setup_.optics[active_]!=target_; }
    bool beginAdjustment(glm::vec3 direction);
    void adjust(float dragFraction, float wheel, bool held, bool fine=false);
    float target() const { return target_; }
    float unlockTime() const { return unlockTime_; }
    Area unlockedRoom() const { return unlockedRoom_; }
    void resetDevice();
    void finishAdjustment();
    void startFilter();
    void startPrism();
    void startCore();
    void startExperiment();
    void restoreEnding();
    bool experimenting() const { return experiment_; }
    bool bankB() const { return bankB_; }
    void swapBank();
    void nextBench();
    bool transfer(int channel, glm::vec3 direction);
    bool completed() const { return completed_; }
    bool blockerPresent() const { return setup_.blockerPresent; }
    lab::Rack rack() const { return area()==Area::Core?setup_.blueFilters:setup_.filters; }
    bool changePlate(int index,glm::vec3 direction);
    Area area() const;

    void reset();
    void move(glm::vec3 displacement, float heading = 0.0f);
    Control aimedControl(glm::vec3 direction) const;
    void toggleBlocker();
    void updateDoors(float seconds);

private:
    Scene scene_;
    lab::Setup setup_;
    glm::vec3 eye_{};
    float heading_ = 0.0f;
    float walkPhase_ = 0, stride_ = 0;
    bool walked_ = false;
    Control active_=Control::None;
    float unlockTime_=-1;
    Area unlockedRoom_=Area::Reflection;
    float raw_=0, target_=0;
    bool snapped_=false, dragging_=false;
    bool completed_ = false;
    bool experiment_=false, bankB_=false;
    lab::Setup alternate_{};

    void refreshScene();
    bool canStandAt(glm::vec3 eye) const;
};
