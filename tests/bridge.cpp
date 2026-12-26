#include "laboratory.hpp"
#include "story.hpp"
#include "profile.hpp"
#include <chrono>
#include "harbor.hpp"
#include "sound.hpp"
#include "spectrum_panel.hpp"

#include <glm/vec2.hpp>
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
        const auto lots=harbor::build();
        bool bounded=true, clear=true, supported=true, separated=true;
        int landmarks=0, vessels=0;
        for(int j=-24;j<24;++j) for(int i=-24;i<24;++i){
            auto lot=lots.data()+harbor::stride*((j+24)*harbor::side+i+24);
            const float x=(i+1)*36.f,z=4+j*36.f;
            for(int k=0;k<int(lot->x);++k){
                auto a=lot[2*k+1],b=lot[2*k+2];
                bounded &= a.x>=x-18 && b.x<=x+18 && a.z>=z-18 && b.z<=z+18 &&
                           a.x<b.x && a.y<b.y && a.z<b.z && b.y<=151;
                if(a.w==harbor::Cabin) ++vessels;
                if(a.w==harbor::Crown) ++landmarks;
                if(i<=-11 && std::abs(z-.47f*x)+.145f*x<25) clear=false;
                if(i==-10 && a.x==-342.f && std::abs(z+.47f*342)<.145f*342+6) supported=false;
                for(int l=0;l<k;++l){
                    auto u=lot[2*l+1],v=lot[2*l+2];
                    if(std::min(v.x,b.x)>std::max(u.x,a.x)+.001f &&
                       std::min(v.y,b.y)>std::max(u.y,a.y)+.001f &&
                       std::min(v.z,b.z)>std::max(u.z,a.z)+.001f) separated=false;
                }
            }
        }
        check(bounded,"city volumes stay inside their lots and altitude range");
        check(separated,"no intersecting harbor structures");
        check(clear && supported,"shipping channel clear and west piers meet land");
        check(landmarks>=4 && vessels==3,"landmark towers and three cargo vessels present");
        lab::Setup building;
        building.reflectionDoor=building.filterDoor=building.prismDoor={1,true};
        const auto finished=lab::makeScene(building);
        std::array<int,materials::count> used{};
        for(const auto& component:finished.structure){
            const int m=int(component.material);
            if(m<=0 || m>=materials::count || component.material!=m) throw std::runtime_error("invalid component material");
            ++used[m];
            if((component.colorFinish.w<0)!=(m==int(Material::Epoxy))) throw std::runtime_error("misassigned flooring");
        }
        bool optical=true;
        for(const auto* parts:{&finished.boxes,&finished.details}) for(auto& b:*parts){
            ++used.at(int(b.material));
            if(b.surface==Surface::Mirror || b.surface==Surface::Glass || b.mesh==Mesh::Prism || b.mesh==Mesh::Guide)
                optical &= b.material!=Material::Glazing;
        }
        check(optical,"instrument optics stay free of window dirt");
        for(int i=1;i<materials::count;++i){
            auto m=materials::library[i];
            if(!used[i] || m.period<=0 || m.roughness<=0 || m.roughness>1 || m.metallic<0 || m.metallic>1)
                throw std::runtime_error("unused or invalid material "+std::to_string(i));
        }
        check(true,"all surface profiles are used and have valid physical parameters");
        check(used[int(Material::Tread)]<45,"tread finish restricted to thresholds and cable covers");
        auto maps=materials::bake();
        check(maps.size()==4*materials::count*materials::resolution*materials::resolution && maps==materials::bake(),
              "procedural microtextures are repeatable and correctly sized");
        auto profile=[](Material m){return materials::library[int(m)];};
        check(profile(Material::Rubber).roughness>profile(Material::Polymer).roughness &&
              profile(Material::Polymer).roughness>profile(Material::Aluminium).roughness &&
              profile(Material::Paper).roughness>profile(Material::Laminate).roughness,
              "rubber, moulded plastic, aluminium, paper and worktop retain distinct finishes");
        bool dimensions=true,wellClear=true,planes=true;
        int panes=0,tiles=0;
        for(const auto& part:finished.structure){
            glm::vec3 size(part.sizeRoughness),center(part.centerMetal);
            dimensions &= size.x>0 && size.y>0 && size.z>0 && std::isfinite(glm::length(size)+glm::length(center));
            if(part.colorFinish.w<0){
                tiles++;
                planes &= std::abs(center.y+size.y*.5f)<.0001f;
                wellClear &= std::abs(center.x-lab::reactor.x)>=2+size.x*.5f ||
                             std::abs(center.z-lab::reactor.z)>=2+size.z*.5f;
            }
        }
        for(auto& part:finished.details) if(part.opacity<.04f && part.size.z>10) ++panes;
        check(dimensions,"architectural instance transforms have positive dimensions");
        check(planes && tiles>400,"raised floors meet the collision plane across four rooms");
        check(wellClear,"floor panels leave the inspection well uncovered");
        check(panes==4,"lab, bridge and analysis glazing have four outer panes");
        for(float opening:{0.f,.5f,1.f}){
            building.reflectionDoor.opening=building.filterDoor.opening=building.prismDoor.opening=opening;
            const auto doors=lab::makeScene(building);
            bool clearOpening=true;
            for(glm::vec2 gate:{glm::vec2(lab::exitX,-8.3f),glm::vec2(lab::finalExitX,lab::finalExitZ),
                               glm::vec2(lab::prismExitX,lab::prismExitZ)}){
                int handles=0;
                for(const auto& part:doors.structure){
                    auto c=part.centerMetal,d=part.sizeRoughness;
                    if(std::abs(c.y-1.32f)<.001f && std::abs(c.z-gate.y-.147f)<.001f){
                        ++handles;
                        clearOpening &= std::abs(c.x-gate.x)+d.x*.5f<=1.361f;
                    }
                    if(std::abs(c.z-gate.y)<.23f && c.y>.2f && c.y<2.8f && opening>0)
                        clearOpening &= std::abs(c.x-gate.x)-d.x*.5f>=opening*1.32f;
                }
                clearOpening &= handles==(opening==1?0:2);
            }
            check(clearOpening,"sliding hardware clears each doorway and retracts behind the jambs");
        }
        Scene isolated;
        isolated.details.push_back({{0,1,0},{1,1,1},{1,1,1}});
        traceBeam(isolated,{-2,1,0},{1,0,0},{1,1,1});
        check(isolated.beams.back().end.x>20,"visual parts cannot intercept light");
        for(float stride : {-1.f,0.f,1.f}){
            lab::Setup pose;
            pose.optics[Control::Mirror]=lab::solutionAngleDegrees;
            pose.player=PlayerPose{{.31f,lab::eyeHeight,-3.1f},0,stride};
            auto scene=lab::makeScene(pose);
            check(!scene.receiverActive && scene.beams[1].end.z>-3.1f,
                  "moving suit blocks the reflected beam");
        }
        Scene walking;
        walking.player=PlayerPose{{0,lab::eyeHeight,0},0,1};
        traceBeam(walking,{-.5f,.90f,-.22f},{1,0,0},{1,1,1});
        check(walking.beams.back().end.x<0,"swinging glove intercepts a ray off the torso");
        walking.player->stride=0;
        traceBeam(walking,{-.5f,.90f,-.22f},{1,0,0},{1,1,1});
        check(walking.beams.back().end.x>10,"the same ray clears the resting suit");
        for(int c=1;c<int(Control::Console);++c){
            auto dial=lab::dial(Control(c));
            if(!dial.name) continue;
            if(dial.low>=dial.high || dial.initial<dial.low || dial.initial>dial.high || dial.fine<=0)
                throw std::runtime_error("invalid continuous range");
        }
        lab::Setup stack;
        stack.optics[Control::Relay]=-45;
        stack.optics[Control::FilterMirror]=135;
        int matches=0;
        for(unsigned mask=0;mask<32;++mask){
            stack.filters=mask;
            auto result=lab::makeScene(stack);
            if(!result.filterSpot || result.filterReceiverActive!=(mask==lab::amberPair))
                throw std::runtime_error("filter stack lost the beam or accepted the wrong color");
            if(result.filterReceiverActive) ++matches;
        }
        check(matches==1,"one of 32 amber stacks satisfies both hue and flux");
        check(SpectrumPanel::plateAt(1280,720,10,10)==-1 &&
              SpectrumPanel::plateAt(1280,720,1010,315)==1,"filter panel hit test scales with window size");
        for(auto dims:{glm::ivec2(800,600),glm::ivec2(960,540),glm::ivec2(1920,1080),glm::ivec2(2560,1080)}){
            int w=dims.x,h=dims.y;
            float unit=SpectrumPanel::scale(w,h)*.86f;
            float left=SpectrumPanel::originX(w,unit),top=SpectrumPanel::originY(h,unit);
            for(int i=0;i<5;++i){
                float y=top+(90+36*i)*unit;
                if(SpectrumPanel::plateAt(w,h,left+20*unit,y+12*unit)!=i ||
                   SpectrumPanel::plateAt(w,h,left+267*unit,y+30*unit)!=i ||
                   SpectrumPanel::plateAt(w,h,left+100*unit,y+33*unit)!=-1)
                    throw std::runtime_error("plate hit zones overlap");
            }
            check(SpectrumPanel::plateAt(w,h,left+270*unit,top+100*unit)==-1,"clicks stay within the five filter rows");
        }
        check(SpectrumPanel::plateAt(0,0,0,0)==-1,"minimized window ignores plate input");
        lab::Setup path;
        check(!lab::makeScene(path).relayHit,"guidance starts on the first relay");
        path.optics[Control::Relay]=-45;
        auto relayOnly=lab::makeScene(path);
        check(relayOnly.relayHit && !relayOnly.filterSpot,"second relay receives light before rack alignment");
        path.optics[Control::FilterMirror]=135;
        auto rackReady=lab::makeScene(path);
        check(rackReady.relayHit && rackReady.filterSpot && !rackReady.filterReceiverActive,"rack guidance requires both aligned mirrors");
        lab::Setup sample;
        sample.filterDoor={1,true};
        sample.optics[Control::Prism]=40.1f;
        sample.optics[Control::Slit]=1;
        sample.optics[Control::Guide]=.1f;
        check(lab::makeScene(sample).prismActive(),"physical aperture accepts small off-grid errors");
        for(int n=0;n<=340;++n){
            sample.optics[Control::Prism]=18+.1f*n;
            sample.optics[Control::Slit]=-1200+2100.f*n/340;
            sample.optics[Control::Guide]=-22+44.f*n/340;
            Scene scene;
            lab::appendPrismRoom(scene,sample);
            for(auto& beam:scene.beams)
                if(!std::isfinite(glm::distance(beam.start,beam.end)))
                    throw std::runtime_error("non-finite beam during continuous sweep");
        }
        std::cout << "PASS continuous prism sweep remains finite through critical angles\n";
        int solutions=0;
        for(float a:{20.f,36.f,40.f,34.f,30.f}){
            for(float r:{-1030.f,-510.f,0.f,320.f,670.f}) for(float g:{-16.f,-8.f,0.f,11.f}){
                lab::Setup sweep;
                sweep.filterDoor={1,true};
                sweep.optics[Control::Prism]=a;
                sweep.optics[Control::Slit]=r;
                sweep.optics[Control::Guide]=g;
                auto state=lab::makeScene(sweep);
                if(state.prismActive()) ++solutions;
                for(auto beam:state.beams){
                    if(!std::isfinite(glm::length(beam.end-beam.start)))
                        throw std::runtime_error("invalid optical segment");
                }
            }
        }
        check(solutions==1,"legacy 100 sample grid retains its calibrated solution");
        Laboratory game;
        game.startPrism();
        check(game.unlockTime()<0,"direct prism start does not replay previous unlocks");
        check(game.area()==Area::Prism && game.filterUnlocked() && game.reflectionUnlocked() &&
              !game.prismUnlocked() && !game.completed(),"direct start leaves the third puzzle unsolved");
        moveZ(game,-32.9f);
        check(game.area()==Area::Filter,"second gate supports backtracking");
        game.reset();
        game.move({.12f,0,0});
        check(game.scene().player->stride!=0,"walking animates the suit");
        game.updateDoors(.016f);
        game.updateDoors(.2f);
        check(game.scene().player->stride==0,"suit returns to rest");
        game.reset();
        moveX(game,-10.f);
        check(game.eye().x>-7.8f && game.eye().x<-7.f,"window blocks player");
        game.reset();
        constexpr glm::vec3 firstMirror{0.40f, 1.44f, -0.30f};
        constexpr glm::vec3 secondMirror{1.37f, 1.44f, -25.25394f};
        constexpr glm::vec3 filterPanel{3.12f, 1.13f, -24.06f};
        auto tune = [&](glm::vec3 target,float value) {
            if(!game.beginAdjustment(aimAt(game,target))) return false;
            auto c=game.active();
            auto d=lab::dial(c);
            game.adjust((value-game.optics()[c])/(d.high-d.low),0,true);
            game.updateDoors(.35f);
            game.adjust(0,0,false);
            game.finishAdjustment();
            return std::abs(game.optics()[c]-value)<.001f;
        };

        check(!game.reflectionUnlocked() && !game.filterUnlocked() && !game.scene().filterSpot,
              "both doors are locked and the second mirror starts misaligned");
        check(!tune(firstMirror,-45), "distant mirror cannot be operated");
        moveX(game, firstMirror.x);
        moveZ(game, 1.75f);
        check(game.beginAdjustment(aimAt(game,firstMirror)),"lock onto a reachable device");
        auto fixedEye=game.eye();
        game.move({0,0,1});
        game.adjust(1.6f/70.f,0,true,true);
        game.updateDoors(.2f);
        check(!game.snapped() && std::abs(game.optics()[Control::Mirror]+14.8f)<.001f,
              "precision drag has eighth sensitivity and avoids snap");
        game.resetDevice();
        game.updateDoors(.2f);
        game.adjust(-30.2f/70.f,0,true);
        game.updateDoors(.04f);
        check(game.eye()==fixedEye && game.moving() && game.optics()[Control::Mirror]<-15 &&
              game.optics()[Control::Mirror]>-45,"motion follows input without moving the player");
        game.updateDoors(.2f);
        check(game.snapped() && game.scene().receiverActive && !game.reflectionUnlocked(),
              "passing a live receiver during a drag never opens a gate");
        game.adjust(-.3f/70.f,0,true);
        check(game.snapped() && game.target()==-45.f,"small jitter does not break a captured tick");
        game.adjust(0,1,true);
        game.updateDoors(.02f);
        check(!game.snapped() && std::abs(game.optics()[Control::Mirror]+44.9f)<.001f,
              "fine wheel input escapes the coarse tick");
        game.adjust(-2,0,true);
        game.updateDoors(.4f);
        check(game.optics()[Control::Mirror]==-75,"mechanical stop clamps overshoot");
        game.resetDevice();
        game.updateDoors(.4f);
        game.finishAdjustment();
        check(game.optics()[Control::Mirror]==-15 && !game.reflectionUnlocked(),"X restores this mirror");
        game.toggleBlocker();
        check(tune(firstMirror,-45) && !game.reflectionUnlocked(),
              "first mirror reflects but its blocked receiver leaves the door locked");
        game.toggleBlocker();
        check(game.scene().receiverActive && game.reflectionUnlocked(),
              "first receiver unlocks the corridor");
        game.updateDoors(.4f);
        check(game.scene().powerTime > .39f, "power sequence starts");
        game.updateDoors(0);
        check(game.unlockedRoom()==Area::Reflection && game.unlockTime()==.4f,
              "unlock feedback follows gameplay time and pauses");
        check(lab::DoorState{.25f,true}.travel()<.25f && lab::DoorState{.75f,true}.travel()>.75f,
              "door travel accelerates then brakes");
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
        check(game.unlockTime()<0,"unlock notification expires and stays dismissed");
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
        auto plate=[&](int i){return game.changePlate(i,aimAt(game,filterPanel));};
        check(plate(0) && plate(2),"two physical sheets can be inserted");
        check(glm::distance(lab::transmission(game.rack()),lab::amberTarget)<.0001f,
              "filter can be set to amber before aligning the beam");
        check(!game.scene().filterSpot && !game.filterUnlocked(), "correct color alone does not solve the room");
        plate(-1);
        moveX(game,2.72f);
        const glm::vec3 relay(1.474f,1.44f,-22.64f);
        check(tune(relay,-30) && !game.scene().filterSpot && tune(relay,-45),"align relay independently");
        moveZ(game,-23.92f);
        moveX(game,1.37f);
        check(game.scene().beams.size()==4,"player interrupts the relay segment");
        moveX(game,2.72f);

        moveX(game, 2.28f);
        moveZ(game, -23.92f);
        check(game.aimedControl(aimAt(game, secondMirror)) == Control::FilterMirror,
              "second mirror is reachable while standing clear of the beam");
        check(tune(secondMirror,125) && !game.scene().filterSpot, "first rotation still misses the target");
        check(tune(secondMirror,135) && game.scene().filterSpot && !game.filterUnlocked(),
              "aligning the mirror sends white light to the target without opening the door");
        const auto& beams = game.scene().beams;
        check(beams.size()==6 && std::abs(beams[2].end.x-1.37f)<.005f &&
              std::abs(beams[3].end.z+25.15f)<.005f && std::abs(beams[4].end.x-3.095f)<.005f &&
              std::abs(beams[5].color.r-.81f)<.001f,"two reflections and energy loss");
        for (int i=2;i<5;++i) check(glm::distance(beams[i].end,beams[i+1].start)<.005f,"joined segments");

        moveZ(game, -23.15f);
        moveX(game, 4.04f);
        plate(1); plate(3);
        check(game.scene().filterSpot->color.b > .69f && !game.filterUnlocked(),
              "aligned blue light paints a spot but leaves the door locked");
        moveX(game, lab::finalExitX);
        moveZ(game, -35.0f);
        check(!game.completed() && game.eye().z > lab::finalExitZ, "locked second gate blocks walking");
        moveZ(game, -23.15f);
        moveX(game, 4.04f);
        plate(-1);
        plate(4); plate(0); plate(2);
        check(!game.filterUnlocked() && game.scene().filterSpot->color.r<.35f,"dim amber cannot trigger the detector");
        check(plate(4) && game.rack()==lab::amberPair,"removing neutral density preserves both dyes");
        check(game.scene().filterReceiverActive && game.filterUnlocked(),
              "aligned amber light unlocks the second gate");
        moveX(game, 4.72f);
        moveZ(game, -25.15f);
        check(!game.scene().filterSpot && !game.scene().filterReceiverActive && game.filterUnlocked(),
              "the player can still block the filtered beam and the solved door stays unlocked");
        moveZ(game, -23.15f);
        check(game.scene().filterReceiverActive, "the receiver recovers when the player leaves the beam");
        game.updateDoors(1.0f);
        moveX(game, lab::finalExitX);
        moveZ(game, -35.1f);
        check(!game.completed() && game.area()==Area::Prism, "second gate leads to the third puzzle");
        moveZ(game,-37.35f);
        moveX(game,.7f);
        moveZ(game,-39.2f);
        check(!game.prismUnlocked() && game.scene().internalReflections>0 &&
              game.scene().internalReflections==lab::wavelengthCount,
              "initial prism redirects the whole input before calibration");
        int reflected=0;
        const auto& initial=game.scene().beams;
        for(std::size_t i=game.scene().prismStart+1;i+1<initial.size();++i){
            if(!initial[i].inGlass || !initial[i+1].inGlass) continue;
            const auto incoming=glm::normalize(initial[i].end-initial[i].start);
            const auto outgoing=glm::normalize(initial[i+1].end-initial[i+1].start);
            const auto normal=lab::prismNormal(1,glm::radians(game.optics()[Control::Prism]));
            if(initial[i].totalReflection && lab::glassIndex(float(initial[i].nm))*glm::length(glm::cross(incoming,normal))>1.f &&
               glm::distance(glm::reflect(incoming,normal),outgoing)<.0001f) ++reflected;
        }
        check(reflected==game.scene().internalReflections,"total internal reflection satisfies the critical angle and reflection law");
        const auto target=lab::prismCenter;
        check(game.aimedControl(aimAt(game,target))==Control::Prism,"prism reachable from safe side");
        for(int i=0;i<6;++i){
            if(!game.beginAdjustment(aimAt(game,target))) throw std::runtime_error("lock failed");
            game.finishAdjustment();
        }
        check(game.optics()[Control::Prism]==20 && !game.scene().split(),"repeated E cannot advance optics");
        check(tune(target,36),"adjust target to 36");
        check(game.optics()[Control::Prism]==36 && !game.prismUnlocked(),"partial dispersion is insufficient");
        check(tune(target,40),"adjust target to 40");
        check(game.optics()[Control::Prism]==40 && game.scene().split() && !game.scene().selected() &&
              !game.prismUnlocked(),"dispersion alone cannot solve the maze");
        moveX(game,-1.67f);
        moveZ(game,-41.f);
        check(game.scene().beams.size()==game.scene().prismStart+1 &&
              !game.scene().selected(),"blocking white light removes the entire fan");
        moveZ(game,-43.5f);
        moveX(game,lab::prismExitX);
        moveZ(game,-52.5f);
        check(!game.completed() && game.eye().z>lab::prismExitZ,"third gate blocks early escape");
        moveZ(game,-43.35f);
        moveX(game,4.7f);
        const glm::vec3 slit{4.36f,1.42f,-45.17f};
        const glm::vec3 guide{6.33f,1.44f,-47.16f};
        check(game.aimedControl(aimAt(game,slit))==Control::Slit,"slit carriage reachable from the illuminated side");
        int firstBand=game.scene().selectedMin;
        check(tune(slit,-510),"adjust slit to -510");
        check(firstBand>0 && game.scene().selectedMin>firstBand && !game.scene().selected(),
              "moving blades changes the transmitted wavelengths");
        check(game.beginAdjustment(aimAt(game,slit)),"lock slit carriage");
        game.adjust(0,1,false);
        game.updateDoors(.02f);
        check(game.optics()[Control::Slit]==-509,"wheel moves the slit one millimetre");
        game.resetDevice();
        game.updateDoors(.4f);
        game.finishAdjustment();
        check(game.optics()[Control::Slit]==-1030 && game.optics()[Control::Prism]==40 &&
              game.filterUnlocked(),"local reset preserves upstream calibration");
        check(tune(slit,0),"adjust slit to 0");
        check(game.scene().guidedHits>=5 && game.scene().alignedHits==0,"total reflection alone does not count as alignment");
        check(game.scene().selected() && game.scene().selectedMin==534 && game.scene().selectedMax==546 &&
              !game.prismUnlocked(),"selected band passes through the real opening but misses the receiver");
        moveZ(game,-42.f);
        moveX(game,8.f);
        moveZ(game,-47.1f);
        check(game.aimedControl(aimAt(game,guide))==Control::Guide,"walk around the shutter to reach the right prism");
        check(tune(guide,-8),"adjust guide to -8");
        check(!game.prismUnlocked(),"wrong guide angle fails");
        check(tune(guide,0),"adjust guide to 0");
        check(game.prismUnlocked() && game.scene().prismActive(),"a reflected green band reaches the hidden detector");
        const auto& prism=game.scene();
        const auto first=prism.prismStart;
        check(prism.dispersed==lab::wavelengthCount && !prism.internalReflections,
              "all visible wavelengths exit the splitter at 40 degrees");
        const auto n0=lab::prismNormal(0,glm::radians(40.f));
        const auto n1=lab::prismNormal(1,glm::radians(40.f));
        auto sine=[](glm::vec3 a,glm::vec3 b){return glm::length(glm::cross(a,b));};
        float maxError=0, previousX=-100;
        bool ordered=true, joined=true;
        int count=0;
        for(auto j=first+1;j+1<prism.coreStart;++j){
            const auto& inner=prism.beams[j];
            if(inner.selected || !inner.inGlass) continue;
            const auto& outer=prism.beams[j+1];
            int nm=lab::firstNm+count++*lab::stepNm;
            float n=lab::glassIndex(float(nm));
            const auto v=glm::normalize(inner.end-inner.start);
            const auto w=glm::normalize(outer.end-outer.start);
            maxError=std::max(maxError,std::abs(sine({1,0,0},n0)-n*sine(v,n0)));
            maxError=std::max(maxError,std::abs(n*sine(v,n1)-sine(w,n1)));
            float screenX=outer.start.x+(-48.f-outer.start.z)*w.x/w.z;
            ordered &= screenX>previousX && inner.nm==nm && outer.nm==nm &&
                       lab::glassIndex(float(nm))>lab::glassIndex(nm+1.f);
            previousX=screenX;
            joined &= inner.inGlass && !outer.inGlass && inner.start==prism.beams[first].end &&
                      !inner.totalReflection && inner.end==outer.start && outer.divergence>0;
        }
        check(maxError<.0001f,"all wavelength samples obey Snell law at entry and exit");
        check(count==201 && ordered && joined,"continuous paths spread monotonically from violet to red");
        check(prism.selectedHits==7 && prism.guidedHits==7 && prism.receivedHits>=5,
              "only the selected band triggers the receiver after total internal reflection");
        int turned=0;
        for(std::size_t j=first+1;j+2<prism.coreStart;++j){
            const auto& part=prism.beams[j];
            if(!part.selected || !part.inGlass || !prism.beams[j+1].inGlass) continue;
            glm::vec3 in=glm::normalize(part.end-part.start);
            glm::vec3 out=glm::normalize(prism.beams[j+1].end-part.end);
            const auto normal=glm::normalize(in-out);
            check(part.totalReflection && std::abs(glm::dot(in,out))<.04f &&
                  lab::glassIndex(float(part.nm))*sine(in,normal)>1.f &&
                  glm::distance(part.end,prism.beams[j+1].start)<.00001f,
                  "guide turns the ray through 90 degrees above critical angle");
            ++turned;
        }
        check(turned==7,"the slit admits exactly seven samples into the guide");
        lab::Setup stop;
        stop.filterDoor={1,true};
        stop.optics[Control::Prism]=40;
        stop.optics[Control::Slit]=stop.optics[Control::Guide]=0;
        stop.player=PlayerPose{{5.27f,lab::eyeHeight,-46.09f},0};
        auto interrupted=lab::makeScene(stop);
        check(interrupted.selected() && !interrupted.guidedHits && !interrupted.prismActive(),
              "body stops the band between the slit and guide");
        stop.player.reset();
        stop.optics[Control::Slit]=-1030;
        auto wrongBand=lab::makeScene(stop);
        check(wrongBand.selectedMin>0 && wrongBand.selectedMax<lab::targetNm-lab::halfBandNm &&
              !wrongBand.prismActive(),"a different band cannot unlock the receiver");
        const glm::vec3 receiver{3.43f,1.44f,-50.01f};
        auto direct=castRay(prism.boxes,slit+glm::vec3(0,0,-.56f),glm::normalize(receiver-slit),5.f);
        check(direct && prism.boxes[direct->boxIndex].center==lab::barrierCenter,
              "physical barrier blocks the direct route to the detector");
        check(lab::spectralColor(580).g>.7f && lab::spectralColor(495).b>.7f &&
              lab::spectralColor(405).r>.15f,"yellow, cyan and violet samples are represented");
        game.updateDoors(1.f);
        moveZ(game,-48.71f);
        moveX(game,4.75f);
        check(game.prismUnlocked() && !game.scene().prismActive() && game.scene().selected() &&
              game.scene().alignedHits>=5,
              "player can interrupt the routed beam without relocking the exit");
        moveX(game,lab::prismExitX);
        check(game.scene().prismActive(),"the hidden detector recovers after the player steps clear");
        moveZ(game,-52.5f);
        moveZ(game,-55);
        check(game.area()==Area::Core && !game.completed() && game.eye().z< -54.9f,
              "the third gate opens into the power room");
        const glm::vec3 desk{3.2f,1,-58.3f};
        check(!game.transfer(0,aimAt(game,desk)),"console cannot be operated remotely");
        moveX(game,-1.8f);
        moveZ(game,-60.2f);
        check(tune({-1.8f,1.44f,-61.7f},-135) && !game.scene().mix.r,"red needs a second bounce");
        moveX(game,-3.37f);
        moveZ(game,-66.9f);
        check(tune({-1.8f,1.44f,-66.9f},135) && game.scene().mix.r>0,"red passes both mirrors");
        moveZ(game,-63.3f);
        moveX(game,4.5f);
        moveZ(game,-65.f);
        check(tune({3.2f,1.44f,-66.8f},0),"rotate green guide");
        moveZ(game,-64.15f);
        moveX(game,6.46f);
        moveZ(game,-65.1f);
        check(tune({4.85f,1.44f,-66.8f},0),"slide green aperture");
        moveZ(game,-64.1f);
        moveX(game,6.66f);
        moveZ(game,-66.8f);
        check(tune({8.58f,1.44f,-66.62f},40) && game.scene().playerInBeam,"body interrupts core dispersion");
        moveZ(game,-63.34f);
        check(game.scene().green.prismActive() && game.scene().mix.g>0,"green enters reactor through slit and TIR");
        auto bluePlate=[&](int i){return game.changePlate(i,aimAt(game,{8.2f,1.44f,-63.34f}));};
        check(bluePlate(1) && bluePlate(3),"install cyan and violet on white source");
        moveZ(game,-60.2f);
        moveX(game,8.2f);
        check(tune({8.2f,1.44f,-61.7f},-45) && game.scene().connected(),
              "three independent routes reach the core");
        game.updateDoors(6);
        check(!game.completed() && !game.scene().charge,"unequal powers cannot trigger reboot");
        moveZ(game,-56.7f);
        moveX(game,3.2f);
        auto shift=[&](int channel){return game.transfer(channel,aimAt(game,desk));};
        check(!shift(2) && shift(0) && shift(0) && !shift(0) && shift(1) && shift(1) &&
              game.scene().white(),"console respects limits and balances three inputs");
        game.updateDoors(1);
        check(game.scene().charge==.5f,"white light charges over two seconds");
        moveX(game,.7f);
        moveZ(game,-61.7f);
        check(!game.scene().charge && !game.scene().mix.r,"blocking a beam resets the timer");
        moveZ(game,-56.7f);
        game.updateDoors(2);
        Story story;
        auto play=[&](float dt,bool skip=false,bool replay=false){
            story.update(dt,game.area(),game.eye(),game.scene().charge>=1,game.completed(),skip,replay);
        };
        play(0);
        check(story.running() && !game.completed(),"ending starts at white lock");
        check(game.scene().charge==1 && !game.completed(),"white locks before reboot");
        moveZ(game,-61.7f);
        game.updateDoors(3);
        play(3);
        check(story.film==3,"reboot and second shot coincide");
        play(.1f,true);
        play(.1f);
        check(!story.running() && game.completed(),"skip returns control without retriggering");
        play(0,false,true);
        check(story.running() && story.film==0,"replay starts at shot one");
        play(Story::length);
        check(!story.running() && game.completed(),"ending releases control after final shot");
        check(game.completed() && game.scene().reboot==1,"reboot persists after crossing a beam");
        game.startCore();
        check(game.unlockTime()<0,"direct core start does not replay previous unlocks");
        check(game.prismUnlocked() && !game.completed() && game.scene().power==glm::ivec3(5,3,1)
              && !game.scene().connected(),"direct start restores unsolved fourth room");
        lab::Setup trial;
        trial.filterDoor=trial.prismDoor={1,true};
        trial.power=glm::ivec3(3);
        trial.optics[Control::Red]=-135;
        trial.optics[Control::RedRelay]=135;
        trial.optics[Control::GreenPrism]=40;
        trial.optics[Control::GreenSlit]=trial.optics[Control::Green]=0;
        trial.optics[Control::Blue]=-45;
        for(unsigned mask=0;mask<32;++mask){
            trial.blueFilters=mask;
            Scene result;
            lab::appendCoreRoom(result,trial);
            if(result.white()!=(mask==lab::bluePair)) throw std::runtime_error("blue purity or energy mismatch");
        }
        trial.blueFilters=lab::bluePair;
        auto lit=lab::makeScene(trial);
        check(lit.green.split() && lit.green.receivedHits==7 && lit.white(),"all 32 blue filter stacks checked");
        for(auto c:{Control::Red,Control::RedRelay,Control::GreenPrism,Control::GreenSlit,
                    Control::Green,Control::Blue}){
            auto missing=trial;
            missing.optics[c]=lab::dial(c).initial;
            if(lab::makeScene(missing).white()) throw std::runtime_error("core route bypass");
        }
        check(lit.white(),"no dial can be skipped at balanced power");
        auto blockedAt=[&](float x,float z){
            for(const auto& box:lit.boxes)
                if(playerOverlaps(box,{x,lab::eyeHeight,z})) return true;
            return false;
        };
        check(blockedAt(-3.96f,3.82f) && blockedAt(-3.61f,4.94f),"lab bench and chair have solid footprints");
        check(blockedAt(-2.95f,-31.97f) && blockedAt(10.74f,-22.24f),"sample cabinets prevent walk-through");
        check(blockedAt(-4.35f,-43.5f) && blockedAt(9.13f,-69.12f),"baffles and pipe risers block movement");
        check(!blockedAt(4.84f,-61.7f) && blockedAt(3.2f,-61.7f),"glass inspection deck remains walkable around core");
        const auto roof=castRay(lit.boxes,{4.88f,1.5f,-60.2f},{0,1,0},12);
        check(roof && std::abs(roof->distance-8.30f)<.01f,"reactor hall roof clears upper catwalk");
        const auto deck=castRay(lit.boxes,{4.85f,1.5f,-61.7f},{0,-1,0},2);
        check(deck && lit.boxes[deck->boxIndex].opacity<.1f,"transparent deck closes the inspection well");
        game.reset();
        story={};
        play(.1f,false,true);
        check(!story.running() && story.line==0,"reset forgets ending and denies premature replay");
        play(6);
        check(story.remaining==0,"room log expires and stays dismissed");
        story.update(.1f,Area::Reflection,{-3,1,4},false,false,false,false);
        check(story.line==5,"optional notebook log near desk");
        Profile userPrefs;
        auto folder=std::filesystem::temp_directory_path()/
            ("LightPathTest-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        auto file=folder/"profile.txt";
        check(!userPrefs.load(file) && userPrefs.unlocked==1,"fresh player starts in reflection lab");
        check(userPrefs.advance(2,false) && userPrefs.save(file),"save the second room checkpoint");
        userPrefs.quality=0; userPrefs.assist=true; userPrefs.resolution=2;
        userPrefs.volume=3; userPrefs.muted=true; userPrefs.sensitivity=7;
        check(userPrefs.advance(4,true) && !userPrefs.advance(1,false) && userPrefs.save(file),
              "atomic replacement retains completion after replay");
        Profile loaded;
        check(loaded.load(file) && loaded.finished && loaded.unlocked==4 && loaded.assist &&
              loaded.muted && loaded.volume==3 && loaded.speed()==1.75f && loaded.width()==1920 &&
              loaded.height()==1080 && !loaded.effects()[2],"read back saved options and chapter");
        std::ofstream(file)<<"LPR1 4 1 2 99 1 0 0 0";
        check(!loaded.load(file) && loaded.resolution==2,"invalid resolution cannot index a preset");
        std::ofstream(file)<<"LPR1 4";
        check(!loaded.load(file) && loaded.volume==3,"truncated profile rejected without partial changes");
        std::filesystem::remove(file);
        std::filesystem::remove(folder);
        Laboratory bench;
        bench.startFilter();
        check(bench.area()==Area::Filter && bench.reflectionUnlocked() && !bench.filterUnlocked()
              && !bench.rack(),"second chapter loads at the unsolved filter bench");
        bench.restoreEnding();
        check(bench.area()==Area::Core && bench.completed() && !bench.experimenting() &&
              bench.scene().white() && bench.scene().reboot==1,"completed game restores powered lab");
        Story restored;
        restored.played=true;
        restored.update(.1f,bench.area(),bench.eye(),true,true,false,false);
        check(!restored.running(),"loading completed game does not auto-play ending");
        restored.update(.1f,bench.area(),bench.eye(),true,true,false,true);
        check(restored.running(),"ending remains replayable after restart");
        bench.startExperiment();
        check(bench.experimenting() && !bench.bankB() && bench.scene().receiverActive &&
              bench.scene().filterReceiverActive && bench.scene().prismActive() && bench.scene().white(),
              "experiment A starts with four calibrated benches");
        bench.updateDoors(9.f);
        check(!bench.scene().charge && !bench.completed() && bench.unlockTime()<0,
              "sandbox cannot start the ending or lock out instruments");
        auto position=bench.eye();
        auto left=sound::listen(bench,{0,0,-1}),right=sound::listen(bench,{0,0,1});
        check(left.beamGain>0 && left.beamPan<0 && std::abs(left.beamPan+right.beamPan)<.001f &&
              left.doorPan<0 && right.doorPan>0,"turning reverses beam and gate azimuth");
        bench.swapBank();
        check(bench.bankB() && !bench.scene().receiverActive && bench.eye()==position &&
              !bench.scene().white() && bench.prismUnlocked(),"bank B keeps open doors and observer");
        for(auto room:{Area::Filter,Area::Prism,Area::Core,Area::Reflection}){
            bench.nextBench();
            bool clear=bench.area()==room;
            for(auto& b:bench.scene().boxes) clear &= !playerOverlaps(b,bench.eye());
            check(clear,"bench jump lands in clear walkable space");
        }
        moveX(bench,firstMirror.x);
        moveZ(bench,1.75f);
        check(bench.beginAdjustment(aimAt(bench,firstMirror)),"sandbox supports live adjustment");
        bench.adjust(0,1,false);
        bench.swapBank();
        check(bench.target()==-45 && !bench.moving(),"switching bank updates the active dial");
        bench.swapBank();
        check(std::abs(bench.target()+14.9f)<.001f,"each bank retains its own edits");
        bench.finishAdjustment();
        std::swap(game,bench);
        game.nextBench();
        std::swap(game,bench);
        check(!game.experimenting() && !game.reflectionUnlocked() && game.eye()==position,
              "campaign position and progress survive an experiment");
        sound::Mixer mix;
        auto state=sound::listen(game,{0,0,-1});
        mix.observe(state);
        std::vector<int16_t> pcm(2*sound::rate);
        mix.render(pcm.data(),sound::rate,0);
        auto peak=[&](){
            int p=0;
            for(int v:pcm) p=std::max(p,std::abs(v));
            return p;
        };
        check(peak()==0,"silent mix at zero volume");
        auto channelDifference=[&](float pan){
            sound::Mixer probe;
            sound::State source;
            source.beamGain=1;
            source.beamPan=pan;
            probe.observe(source);
            probe.render(pcm.data(),sound::rate,.8f);
            double diff=0;
            for(int j=0;j<sound::rate;++j)
                diff+=double(pcm[2*j])*pcm[2*j]-double(pcm[2*j+1])*pcm[2*j+1];
            return diff;
        };
        check(channelDifference(-.85f)>0 && channelDifference(.85f)<0,
              "offline stereo energy follows the nearer side of the beam");
        state.doors=1;
        mix.observe(state);
        mix.render(pcm.data(),sound::rate,.82f);
        check(peak()>2000 && peak()<31000,"door sequence produces audible PCM without clipping");
        mix.render(pcm.data(),sound::rate,0);
        check(pcm.back()==0,"mute settles to silence");
        check(game.scene().powerTime==0 && !game.prismUnlocked() && !game.completed() && !game.reflectionUnlocked() && !game.filterUnlocked() &&
              game.rack()==0 && !game.scene().filterSpot,
              "reset restores all four rooms");
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
