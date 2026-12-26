#include "laboratory.hpp"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <array>
#include <cmath>

Laboratory::Laboratory()
{
    reset();
}

void Laboratory::reset()
{
    eye_ = {4.4f, lab::eyeHeight, 6.95f};
    heading_ = glm::radians(41.0f);
    setup_ = {};
    experiment_=bankB_=false;
    walkPhase_ = stride_ = 0;
    walked_ = false;
    active_=Control::None;
    dragging_=snapped_=false;
    unlockTime_=-1;
    completed_ = false;
    refreshScene();
}

void Laboratory::startFilter()
{
    reset();
    eye_={lab::exitX,lab::eyeHeight,-21.55f};
    heading_=glm::radians(-5.f);
    setup_.optics[Control::Mirror]=lab::solutionAngleDegrees;
    setup_.powerTime=lab::sunsetDuration;
    setup_.reflectionDoor={1,true};
    refreshScene();
}

void Laboratory::startPrism()
{
    reset();
    eye_={lab::finalExitX,lab::eyeHeight,-36.72f};
    heading_=glm::radians(25.f);
    setup_.optics[Control::Mirror]=setup_.optics[Control::Relay]=lab::solutionAngleDegrees;
    setup_.optics[Control::FilterMirror]=lab::filterMirrorSolutionDegrees;
    setup_.filters=lab::amberPair;
    setup_.powerTime=lab::sunsetDuration;
    setup_.reflectionDoor=setup_.filterDoor={1,true};
    refreshScene();
}

void Laboratory::startCore()
{
    startPrism();
    setup_.optics[Control::Prism]=40;
    setup_.optics[Control::Slit]=setup_.optics[Control::Guide]=0;
    setup_.prismDoor={1,true};
    eye_={lab::prismExitX,lab::eyeHeight,-54.7f};
    heading_=glm::radians(-20.f);
    refreshScene();
}

void Laboratory::startExperiment()
{
    reset();
    experiment_=true;
    setup_.reflectionDoor=setup_.filterDoor=setup_.prismDoor={1,true};
    setup_.powerTime=lab::sunsetDuration;
    alternate_=setup_;
    auto& o=setup_.optics;
    o[Control::Mirror]=o[Control::Relay]=lab::solutionAngleDegrees;
    o[Control::FilterMirror]=lab::filterMirrorSolutionDegrees;
    o[Control::Prism]=o[Control::GreenPrism]=40;
    o[Control::Slit]=o[Control::Guide]=o[Control::GreenSlit]=o[Control::Green]=0;
    o[Control::Red]=-135;
    o[Control::RedRelay]=135;
    o[Control::Blue]=-45;
    setup_.power=glm::ivec3(3);
    setup_.filters=lab::amberPair;
    setup_.blueFilters=lab::bluePair;
    refreshScene();
}

void Laboratory::restoreEnding()
{
    startExperiment();
    experiment_=false;
    setup_.charge=setup_.reboot=1.f;
    completed_=true;
    eye_={lab::prismExitX,lab::eyeHeight,-54.7f};
    heading_=glm::radians(-20.f);
    refreshScene();
}

void Laboratory::swapBank()
{
    if(!experiment_) return;
    if(active_!=Control::None) setup_.optics[active_]=target_;
    // Only swap optical parameters. Keep the observer, doors and test blocker.
    std::swap(setup_.optics,alternate_.optics);
    std::swap(setup_.filters,alternate_.filters);
    std::swap(setup_.blueFilters,alternate_.blueFilters);
    std::swap(setup_.power,alternate_.power);
    bankB_=!bankB_;
    if(active_!=Control::None) raw_=target_=setup_.optics[active_];
    snapped_=dragging_=false;
    refreshScene();
}

void Laboratory::nextBench()
{
    if(!experiment_) return;
    finishAdjustment();
    switch(area()){
    case Area::Reflection: case Area::Observation: eye_={lab::exitX,lab::eyeHeight,-21.55f}; break;
    case Area::Filter: eye_={lab::finalExitX,lab::eyeHeight,-36.72f}; break;
    case Area::Prism: eye_={lab::prismExitX,lab::eyeHeight,-54.7f}; break;
    case Area::Core: eye_={4.4f,lab::eyeHeight,6.95f}; break;
    }
    stride_=walkPhase_=0;
    walked_=false;
    refreshScene();
}

bool Laboratory::transfer(int channel, glm::vec3 direction)
{
    if(active_!=Control::None || channel<0 || channel>=3 || setup_.charge>=1 || aimedControl(direction)!=Control::Console)
        return false;
    int next=(channel+1)%3;
    if(setup_.power[channel]<=1 || setup_.power[next]>=5) return false;
    --setup_.power[channel];
    ++setup_.power[next];
    refreshScene();
    return true;
}

void Laboratory::refreshScene()
{
    setup_.showNormal=active_==Control::Mirror;
    setup_.player = PlayerPose{eye_, heading_, stride_};
    scene_ = lab::makeScene(setup_);
    if(setup_.charge<1 && !scene_.white()) setup_.charge=scene_.charge=0;
    // A ray sweeping across a detector during a drag must not latch a door.
    if(dragging_ || moving()) return;
    const bool firstUnlocked = reflectionUnlocked() || scene_.receiverActive;
    const bool secondUnlocked = filterUnlocked() || (firstUnlocked && scene_.filterReceiverActive);
    const bool thirdUnlocked=prismUnlocked() || (secondUnlocked && scene_.prismActive());
    if (firstUnlocked != reflectionUnlocked() || secondUnlocked != filterUnlocked() ||
        thirdUnlocked!=prismUnlocked()) {
        unlockedRoom_=thirdUnlocked!=prismUnlocked()?Area::Prism:
                      secondUnlocked!=filterUnlocked()?Area::Filter:Area::Reflection;
        unlockTime_=0;
        setup_.reflectionDoor.unlocked = firstUnlocked;
        setup_.filterDoor.unlocked = secondUnlocked;
        setup_.prismDoor.unlocked = thirdUnlocked;
        scene_ = lab::makeScene(setup_);
    }
}

Area Laboratory::area() const
{
    if (eye_.z < lab::prismExitZ) return Area::Core;
    if (eye_.z < lab::finalExitZ) return Area::Prism;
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
    if(active_!=Control::None) return;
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
    if (eye_ != previousEye) {
        walkPhase_ = std::fmod(walkPhase_+glm::distance(eye_,previousEye)*4.65f,6.2831853f);
        stride_ = std::sin(walkPhase_);
        walked_ = true;
    }
    if (eye_ != previousEye || rotated) {
        refreshScene();
    }
}

Control Laboratory::aimedControl(glm::vec3 direction) const
{
    constexpr float reach = 2.6f;
    const auto hit = castRay(scene_.boxes, eye_, direction, reach);
    return hit ? scene_.boxes[hit->boxIndex].control : Control::None;
}

bool Laboratory::beginAdjustment(glm::vec3 direction)
{
    if(active_!=Control::None) return false;
    auto c=aimedControl(direction);
    if(!lab::dial(c).name || (c>=Control::Red && setup_.charge>=1)) return false;
    active_=c;
    raw_=target_=setup_.optics[c];
    dragging_=snapped_=false;
    refreshScene();
    return true;
}

void Laboratory::adjust(float dragFraction, float wheel, bool held, bool fine)
{
    if(active_==Control::None) return;
    const auto d=lab::dial(active_);
    bool released=dragging_ && !held;
    dragging_=held;
    // Keep an independent unsnapped pointer so small movements can leave a tick.
    if(dragFraction!=0){
        raw_=std::clamp(raw_+dragFraction*(d.high-d.low)*(fine?.125f:1.f),d.low,d.high);
        float tick=std::round(raw_/d.tick)*d.tick;
        // Hysteresis prevents chatter near a tick. Fine drag bypasses it.
        snapped_=!fine && std::abs(tick-raw_)<=d.tick*(snapped_?.125f:.075f);
        target_=snapped_?tick:raw_;
    }
    if(wheel!=0){
        raw_=target_=std::clamp(target_+wheel*d.fine,d.low,d.high);
        snapped_=false;
    }
    if(released && !moving()) refreshScene();
}

void Laboratory::resetDevice()
{
    if(active_==Control::None) return;
    raw_=target_=lab::dial(active_).initial;
    snapped_=false;
}

void Laboratory::finishAdjustment()
{
    if(active_==Control::None) return;
    setup_.optics[active_]=target_;
    active_=Control::None;
    dragging_=snapped_=false;
    refreshScene();
}

bool Laboratory::changePlate(int index,glm::vec3 direction)
{
    bool blue=area()==Area::Core;
    if(index< -1 || index>=int(lab::plates.size()) || (blue && setup_.charge>=1) ||
       aimedControl(direction)!=(blue?Control::BlueFilter:Control::Filter)) return false;
    auto& mask=blue?setup_.blueFilters:setup_.filters;
    mask=index<0?0:mask^(1u<<index);
    refreshScene();
    return true;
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
    if(unlockTime_>=0){
        unlockTime_+=seconds;
        if(unlockTime_>=2.6f) unlockTime_=-1;
    }
    bool changed = false;
    if(moving() && seconds>0){
        auto& value=setup_.optics[active_];
        auto d=lab::dial(active_);
        // Slew limit for long throws, exponential braking near the setpoint.
        float gap=target_-value;
        float limit=seconds*4.f*(d.high-d.low);
        float step=std::clamp(gap*(-std::expm1(-36.f*seconds)),-limit,limit);
        value=std::abs(gap)<=d.fine*1.01f || std::abs(gap-step)<d.fine*.2f
             ?target_:value+step;
        changed=true;
    }
    if(!experiment_ && !completed_ && seconds>0 && !changed && !dragging_ && (scene_.white() || setup_.charge>=1)){
        float charging=std::min(seconds,(1-setup_.charge)*2.f);
        setup_.charge=std::min(1.f,setup_.charge+charging*.5f);
        setup_.reboot=std::min(1.f,setup_.reboot+(seconds-charging)/3.f);
        if(setup_.charge>=1 && active_>=Control::Red) finishAdjustment();
        completed_=setup_.reboot>=1;
        changed=true;
    }
    if (!walked_ && stride_!=0 && seconds>0) {
        stride_ -= std::clamp(stride_,-seconds*7.f,seconds*7.f);
        if (stride_==0) walkPhase_=0;
        changed=true;
    }
    walked_=false;
    if (reflectionUnlocked() && setup_.powerTime < lab::sunsetDuration) {
        setup_.powerTime = std::min(lab::sunsetDuration, setup_.powerTime + seconds);
        changed = true;
    }
    for (auto* door : {&setup_.reflectionDoor, &setup_.filterDoor, &setup_.prismDoor}) {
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
