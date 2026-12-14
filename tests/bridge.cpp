#include "laboratory.hpp"
#include "spectrum_panel.hpp"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void check(bool pass, const char* message)
{
    if (!pass) {
        throw std::runtime_error(message);
    }
    std::cout << "PASS " << message << '\n';
}

void moveX(Laboratory& game, float x) { game.move({x - game.eye().x, 0, 0}); }
void moveZ(Laboratory& game, float z) { game.move({0, 0, z - game.eye().z}); }
glm::vec3 aimAt(const Laboratory& game, glm::vec3 target)
{
    return glm::normalize(target - game.eye());
}
}

int main()
{
    try {
        Laboratory game;
        moveX(game,-10.f);
        check(game.eye().x>-7.8f && game.eye().x<-7.f,"window blocks player");
        game.reset();
        constexpr glm::vec3 firstMirror{0.40f, 1.44f, -0.30f};
        constexpr glm::vec3 secondMirror{1.37f, 1.44f, -25.25394f};
        constexpr glm::vec3 filterPanel{3.12f, 1.13f, -24.06f};
        auto use = [&](glm::vec3 target) { return game.interact(aimAt(game, target)); };

        check(!game.reflectionUnlocked() && !game.filterUnlocked() && !game.scene().filterSpot,
              "both doors are locked and the second mirror starts misaligned");
        check(!use(firstMirror), "distant mirror cannot be operated");
        moveX(game, firstMirror.x);
        moveZ(game, 1.75f);
        game.toggleBlocker();
        check(use(firstMirror) && use(firstMirror) && !game.reflectionUnlocked(),
              "first mirror reflects but its blocked receiver leaves the door locked");
        game.toggleBlocker();
        check(game.scene().receiverActive && game.reflectionUnlocked(),
              "first receiver unlocks the corridor");
        game.updateDoors(.4f);
        check(game.scene().powerTime > .39f, "power sequence starts");
        game.updateDoors(1.5f);
        moveX(game, lab::exitX);
        moveZ(game, -12.4f);
        check(game.area() == Area::Observation, "first gate leads to the observation corridor");
        moveX(game, -1.f);
        check(game.eye().x>1.49f && game.eye().x<2.f,"left curtain wall");
        moveX(game, 8.f);
        check(game.eye().x<4.91f && game.eye().x>4.2f,"right curtain wall");
        moveX(game,lab::exitX);
        moveX(game,4.04f);
        moveZ(game,-21.5f);
        check(game.area()==Area::Observation && game.eye().z < -19.9f,"entrance waits for power");
        game.updateDoors(3.f);
        moveZ(game,-21.5f);
        check(game.area()==Area::Filter,"last bay opens the entrance");
        moveZ(game,-16.f);
        moveX(game,lab::exitX);
        game.updateDoors(40.f);
        moveZ(game,-5.f);
        check(game.area()==Area::Reflection && game.scene().powerTime==lab::sunsetDuration,"night survives backtracking");
        moveZ(game,-16.f);
        moveX(game, 2.48f);
        moveZ(game, -21.0f);
        check(game.area() == Area::Observation, "observation glass remains solid");
        moveZ(game, -19.25f);
        moveX(game, 4.04f);
        moveZ(game, -23.15f);
        check(game.area() == Area::Filter, "player enters the second room through its side opening");

        check(game.aimedControl(aimAt(game,filterPanel))==Control::Filter,"panel can be reached");
        game.setRGB(lab::amberTarget);
        check(game.rgb()==lab::amberTarget,
              "filter can be set to amber before aligning the beam");
        check(!game.scene().filterSpot && !game.filterUnlocked(), "correct color alone does not solve the room");
        game.setRGB(glm::vec3(1));
        moveX(game,2.72f);
        const glm::vec3 relay(1.474f,1.44f,-22.64f);
        check(use(relay) && !game.scene().filterSpot && use(relay),"align relay independently");
        moveZ(game,-23.92f);
        moveX(game,1.37f);
        check(game.scene().beams.size()==4,"player interrupts the relay segment");
        moveX(game,2.72f);

        moveX(game, 2.28f);
        moveZ(game, -23.92f);
        check(game.aimedControl(aimAt(game, secondMirror)) == Control::FilterMirror,
              "second mirror is reachable while standing clear of the beam");
        check(use(secondMirror) && !game.scene().filterSpot, "first rotation still misses the target");
        check(use(secondMirror) && game.scene().filterSpot && !game.filterUnlocked(),
              "aligning the mirror sends white light to the target without opening the door");
        const auto& beams = game.scene().beams;
        check(beams.size()==6 && std::abs(beams[2].end.x-1.37f)<.005f &&
              std::abs(beams[3].end.z+25.15f)<.005f && std::abs(beams[4].end.x-3.095f)<.005f &&
              std::abs(beams[5].color.r-.81f)<.001f,"two reflections and energy loss");
        for (int i=2;i<5;++i) check(glm::distance(beams[i].end,beams[i+1].start)<.005f,"joined segments");

        moveZ(game, -23.15f);
        moveX(game, 4.04f);
        game.setRGB({.1f,.4f,.94f});
        check(game.scene().filterSpot->color.b > .73f && !game.filterUnlocked(),
              "aligned blue light paints a spot but leaves the door locked");
        moveX(game, lab::finalExitX);
        moveZ(game, -35.0f);
        check(!game.completed() && game.eye().z > lab::finalExitZ, "locked final gate blocks walking");
        moveZ(game, -23.15f);
        moveX(game, 4.04f);
        game.setRGB(lab::amberTarget*.4f);
        check(!game.filterUnlocked(),"dim amber cannot trigger the detector");
        SpectrumPanel sliders;
        const float left=sliders.originX(1280,1.5f), top=sliders.originY(720,1.5f);
        for(int i=0;i<3;++i){
            const auto y=top+(112+39*i)*1.5f;
            auto rgb=sliders.update(1280,720,left+80,y,true,true,game.rgb());
            auto x=left+(45+170*glm::vec3(.96f,.5f,.13f)[i])*1.5f;
            game.setRGB(sliders.update(1280,720,x,y,false,true,rgb));
            sliders.update(1280,720,x,y,false,false,game.rgb());
        }
        check(glm::distance(game.rgb(),glm::vec3(.96f,.5f,.13f))<.001f,"mouse drag sets each individual channel");
        check(game.scene().filterReceiverActive && game.filterUnlocked(),
              "aligned amber light unlocks the final gate");
        moveX(game, 4.72f);
        moveZ(game, -25.15f);
        check(!game.scene().filterSpot && !game.scene().filterReceiverActive && game.filterUnlocked(),
              "the player can still block the filtered beam and the solved door stays unlocked");
        moveZ(game, -23.15f);
        check(game.scene().filterReceiverActive, "the receiver recovers when the player leaves the beam");
        game.updateDoors(1.0f);
        moveX(game, lab::finalExitX);
        moveZ(game, -35.1f);
        check(game.completed(), "walking through the second gate completes both puzzles");
        game.reset();
        check(game.scene().powerTime==0 && !game.completed() && !game.reflectionUnlocked() && !game.filterUnlocked() &&
              game.rgb()==glm::vec3(1) && !game.scene().filterSpot,
              "reset restores both mirror angles and the clear filter");
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
