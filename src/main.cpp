#include "laboratory.hpp"
#include "renderer.hpp"
#include "story.hpp"
#include "sound.hpp"
#include "spectrum_panel.hpp"
#include "hud.hpp"

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr glm::vec3 up{0, 1, 0};

struct Capture {
    std::string path;
    Control dial=Control::None;
    Area view = Area::Reflection;
    FilterColor filter = FilterColor::Clear;
    int mirrorCloseup = 0;
    bool emitterView=false, receiverView=false, impact=false, axial=false;
    bool prismClose=false, guideView=false, slitView=false, startPrism=false, startCore=false, coreClose=false;
    bool windowView = false, hall=false, well=false, bench=false, samples=false;
    bool deskDetail=false, lockDetail=false;
    bool streetView = false, harbor=false, gate=false, overhead=false, hatch=false;
    float elapsed = -1.f;
    float ending=-1, sceneTime=0;
    bool sequence=false, record=false, help=false;
    bool panel = false;
    bool benchmark = false, hint=false, experiment=false;
    bool hd = false, menu=false, assist=false;
    int quality=2, frames=90;
    bool solved = false;
    bool blocker = false;
    bool playerBlocks = false;
    bool unaligned = false;
};

struct Camera {
    float yaw = -131.0f;
    float pitch = -3.0f;

    float heading() const { return glm::radians(-yaw - 90.0f); }

    glm::vec3 forward() const
    {
        float azimuth = glm::radians(yaw);
        float elevation = glm::radians(pitch);
        return {glm::cos(azimuth) * glm::cos(elevation), glm::sin(elevation),
                glm::sin(azimuth) * glm::cos(elevation)};
    }

    glm::vec3 movement(GLFWwindow* window, float seconds) const
    {
        const glm::vec3 direction = forward();
        const glm::vec3 horizontal = glm::normalize(glm::vec3(direction.x, 0, direction.z));
        const glm::vec3 right = glm::normalize(glm::cross(horizontal, up));
        auto axis = [&](int positive, int negative) {
            return static_cast<float>(glfwGetKey(window, positive) - glfwGetKey(window, negative));
        };
        const glm::vec3 directionInput = horizontal * axis(GLFW_KEY_W, GLFW_KEY_S)
                                       + right * axis(GLFW_KEY_D, GLFW_KEY_A);
        const float length = glm::length(directionInput);
        return length > 0.0f ? directionInput * (3.6f * seconds / length) : glm::vec3(0.0f);
    }
};

// Fixed overhead view keeps the receiver clear of the sliders without moving the player.
constexpr glm::vec3 monitorEye{1.05f, 3.15f, -21.16f};
const Camera monitorCamera{-38.f,-16.f};
constexpr glm::vec3 coreEye{6.72f,4.72f,-54.02f};
const Camera coreCamera{-111.f,-20.f};
constexpr glm::vec3 galleryEye{6.67f,4.53f,-36.53f};
constexpr glm::vec3 guideEye{8.18f,3.05f,-49.76f};
const Camera guideCamera{150.f,-22.f};
const Camera galleryCamera{-114.f,-18.5f};

struct View {
    glm::vec3 eye;
    Camera camera;
};

View workView(Control c){
    switch(c){
    case Control::GreenSlit: return {{7.24f,2.33f,-66.77f},{-179.f,-21.f}};
    case Control::GreenPrism: return {{6.14f,4.13f,-62.72f},{-88.f,-31.f}};
    case Control::Green: return {{.87f,4.35f,-68.53f},{44.f,-25.f}};
    case Control::BlueFilter: return {{5.33f,3.44f,-60.38f},{-34.f,-23.f}};
    case Control::Red: return {{-3.71f,4.18f,-57.35f},{-47.f,-25.f}};
    case Control::RedRelay: return {{-3.72f,4.08f,-60.f},{-54.f,-25.f}};
    case Control::Blue: return {{10.24f,4.22f,-57.43f},{-135.f,-27.f}};
    case Control::Mirror: return {{4.48f,4.15f,2.46f},{-133.f,-21.f}};
    case Control::Relay: return {{5.83f,3.97f,-21.38f},{-146.f,-25.f}};
    case Control::FilterMirror: return {{.43f,3.08f,-21.22f},{-54.f,-19.f}};
    case Control::Prism: return {galleryEye,galleryCamera};
    case Control::Slit: return {{1.32f,2.48f,-42.55f},{-42.f,-13.f}};
    case Control::Guide: return {guideEye,guideCamera};
    default: return {coreEye,coreCamera};
    }
}

void drawFrame(Renderer& renderer, const Scene& scene, glm::vec3 eye,
               const Camera& camera, int width, int height, float time = 0)
{
    const auto projection = glm::perspective(glm::radians(54.0f), float(width) / float(height), 0.06f, 50.0f);
    const auto view = glm::lookAt(eye, eye + camera.forward(), up);
    renderer.draw(scene, projection * view, eye, width, height, time);
}

void finale(Renderer& renderer,const Scene& scene,int w,int h,float t){
    int shot=std::min(3,int(t/3));
    float elapsed=t-3*shot, duration=shot==3?4:3;
    float u=glm::smoothstep(0.f,duration,elapsed);
    View v;
    switch(shot){
    case 0: v={{5.1f-.77f*u,2.12f+.62f*u,-58.95f+.56f*u},{-125.f+15*u,-6.f+21*u}}; break;
    case 1: v={{.72f+1.18f*u,1.77f+.94f*u,-54.06f-.89f*u},{-72.f-7*u,12.5f-6*u}}; break;
    case 2: v={{3.38f,lab::eyeHeight,-10.25f-3.6f*u},{-123.f-39*u,-4.f}}; break;
    default:v={{-5.5f-1.4f*u,lab::eyeHeight+.23f*u,2.2f},{-157.f-11*u,-3.f-9*u}}; break;
    }
    renderer.grid=glm::smoothstep(6.f,11.f,t);
    drawFrame(renderer,scene,v.eye,v.camera,w,h,t);
    float edge=std::min(elapsed,duration-elapsed);
    renderer.caption(w,h,7+shot,glm::smoothstep(.15f,.51f,edge),true,1-glm::smoothstep(0.f,.21f,edge));
}

void captureFrame(const std::string& path, int width, int height)
{
    std::vector<char> data(static_cast<std::size_t>(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, data.data());
    std::ofstream file(path, std::ios::binary);
    file << "P6\n" << width << ' ' << height << "\n255\n";
    const std::size_t rowBytes = static_cast<std::size_t>(width) * 3;
    for (int y = height - 1; y >= 0; --y) {
        file.write(data.data() + y * rowBytes, static_cast<std::streamsize>(rowBytes));
    }
    if (!file) {
        throw std::runtime_error("Could not write capture: " + path);
    }
}

bool pressed(GLFWwindow* window, int key, bool& wasDown)
{
    const bool down = glfwGetKey(window, key) == GLFW_PRESS;
    const bool justPressed = down && !wasDown;
    wasDown = down;
    return justPressed;
}

void run(GLFWwindow* window, const Capture& capture, const std::filesystem::path& root)
{
    Renderer renderer;
    renderer.initialize(root / "assets" / "materials");
    Hud hud(root/"assets");
    Camera camera;
    Laboratory game;
    Profile prefs;
    prefs.assist=capture.assist;
    prefs.quality=capture.quality;
    renderer.effects=prefs.effects();
    glEnable(GL_MULTISAMPLE);

    if(capture.startCore){
        game.startCore();
        camera={-70.f,6.f};
    }else if(capture.startPrism){
        game.startPrism();
        camera={-115.f,-6.f};
    }
    if (!capture.path.empty()) {
        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width <= 0 || height <= 0) {
            throw std::runtime_error("No framebuffer is available for capture");
        }
        lab::Setup setup;
        const bool firstSolved = capture.solved || capture.view != Area::Reflection || capture.mirrorCloseup != 0;
        auto& optics=setup.optics;
        if(firstSolved) optics[Control::Mirror]=lab::solutionAngleDegrees;
        if(!capture.unaligned || capture.view==Area::Prism || capture.view==Area::Core)
            optics[Control::FilterMirror]=lab::filterMirrorSolutionDegrees;
        setup.blockerPresent = capture.blocker;
        optics[Control::Relay]=lab::solutionAngleDegrees;
        if(capture.filter==FilterColor::Amber) setup.filters=lab::amberPair;
        if(capture.filter==FilterColor::Blue) setup.filters=lab::bluePair;

        glm::vec3 eye = game.eye();
        if(capture.view==Area::Core){
            setup.filters=lab::amberPair;
            optics[Control::Prism]=40;
            optics[Control::Slit]=optics[Control::Guide]=0;
            setup.reflectionDoor=setup.filterDoor=setup.prismDoor={1,true};
            setup.powerTime=lab::sunsetDuration;
            if(capture.solved){
                if(!capture.unaligned) optics[Control::Red]=-135;
                optics[Control::RedRelay]=135;
                optics[Control::GreenPrism]=40;
                optics[Control::GreenSlit]=optics[Control::Green]=0;
                setup.blueFilters=lab::bluePair;
                optics[Control::Blue]=-45;
                setup.power=glm::ivec3(3);
                if(!capture.playerBlocks && !capture.unaligned) setup.charge=setup.reboot=1;
            }
            eye=capture.startCore?game.eye():capture.coreClose?glm::vec3(5.1f,2.12f,-58.95f):coreEye;
            camera=capture.startCore?camera:capture.coreClose?Camera{-125.f,-6.f}:coreCamera;
            if(capture.hall){eye={.72f,1.77f,-54.06f}; camera={-72.f,12.5f};}
            if(capture.well){eye={5.14f,2.53f,-59.79f}; camera={-136.f,-42.f};}
        }else if(capture.view==Area::Prism){
            setup.filters=lab::amberPair;
            setup.filterDoor={1,true};
            if(capture.solved){
                optics[Control::Prism]=40;
                optics[Control::Slit]=0;
                if(!capture.unaligned) optics[Control::Guide]=0;
            }
            setup.powerTime=lab::sunsetDuration;
            eye=capture.prismClose?glm::vec3(-1.86f,2.52f,-39.36f):galleryEye;
            camera=capture.prismClose?Camera{-40.f,-22.f}:galleryCamera;
            if(capture.guideView){
                eye=guideEye;
                camera=guideCamera;
            }else if(capture.slitView){
                eye={1.32f,2.48f,-42.55f};
                camera={-42.f,-13.f};
            }else if(capture.startPrism){
                eye=game.eye();
                camera={-115.f,-6.f};
                setup.player=PlayerPose{eye,camera.heading()};
            }
        }else if(capture.deskDetail){
            eye={-2.66f,1.36f,4.93f};
            camera={-126.f,-23.f};
        }else if(capture.lockDetail){
            eye={2.66f,1.49f,-7.28f};
            camera={-61.f,-9.f};
        }else if(capture.gate){
            eye={1.23f,1.62f,-4.03f};
            camera={-65.f,0.f};
        }else if(capture.overhead){
            eye={4.34f,1.62f,5.21f};
            camera={-122.f,23.f};
        }else if(capture.hatch){
            eye={4.75f,1.62f,-.94f};
            camera={21.f,11.f};
        } else if(capture.bench){
            eye={-1.85f,1.67f,5.73f};
            camera={-132.f,-10.f};
        } else if(capture.samples){
            eye={3.36f,1.83f,-28.55f};
            camera={-133.f,0.f};
        } else if(capture.impact){
            eye={3.69f,1.57f,-26.38f};
            camera={49.f,-9.f};
            setup.player=PlayerPose{{4.72f,lab::eyeHeight,-25.15f},glm::radians(90.f)};
        } else if(capture.axial){
            eye={-2.4f,1.44f,-.3f};
            camera={180.f,0.f};
        } else if (capture.emitterView || capture.receiverView) {
            const auto target=capture.emitterView ? glm::vec3(-5.12f,1.30f,-.30f) : glm::vec3(.4f,1.34f,-5.81f);
            eye=target+(capture.emitterView?glm::vec3(1.35f,.47f,1.24f):glm::vec3(-.72f,.28f,1.69f));
            const auto dir=glm::normalize(target-eye);
            camera={glm::degrees(glm::atan(dir.z,dir.x)),glm::degrees(glm::asin(dir.y))};
        } else if (capture.streetView) {
            eye={-7.50f,lab::eyeHeight,1.54f};
            camera={-145.f,-57.f};
        } else if (capture.windowView) {
            eye = {-5.5f, lab::eyeHeight, 2.2f};
            camera.yaw = -160.0f;
            camera.pitch = capture.harbor?-10.f:2.0f;
            if(capture.harbor){eye.x=-7.45f;camera.yaw=-163.f;}
        } else if (capture.mirrorCloseup != 0) {
            eye = capture.mirrorCloseup == 1
                ? glm::vec3{-1.37f, lab::eyeHeight, -1.97f}
                : glm::vec3{-1.90f, lab::eyeHeight, -1.20f};
            const glm::vec3 toMirror = glm::vec3(0.40f, 1.44f, -0.30f) - eye;
            camera.yaw = glm::degrees(glm::atan(toMirror.z, toMirror.x));
            camera.pitch = glm::degrees(glm::asin(glm::normalize(toMirror).y));
            setup.player = PlayerPose{eye, camera.heading()};
        } else if (capture.view == Area::Observation) {
            eye = {3.38f, lab::eyeHeight, -10.25f};
            camera.yaw = -103.0f;
        } else if (capture.view == Area::Filter) {
            eye = capture.panel ? monitorEye : glm::vec3{8.5f,3.1f,-21.28f};
            camera = capture.panel ? monitorCamera : Camera{-145.f,-15.f};
        }
        if(capture.playerBlocks && capture.view==Area::Core){
            setup.player=PlayerPose{{.7f,lab::eyeHeight,-61.7f},0};
        }else if(capture.playerBlocks && capture.view==Area::Prism){
            setup.player=PlayerPose{{5.31f,lab::eyeHeight,-46.13f},glm::radians(50.f)};
        } else if (capture.playerBlocks) {
            setup.player = PlayerPose{capture.view == Area::Reflection
                ? glm::vec3{0.31f, lab::eyeHeight, -3.1f}
                : glm::vec3{4.72f, lab::eyeHeight, -25.15f}, glm::radians(15.0f)};
        }
        setup.showNormal=capture.dial==Control::Mirror;
        if(capture.dial!=Control::None){
            auto v=workView(capture.dial);
            eye=v.eye;
            camera=v.camera;
        }
        Scene scene = lab::makeScene(setup);
        if (scene.receiverActive) {
            setup.powerTime = capture.elapsed >= 0 ? capture.elapsed :
                (capture.view == Area::Observation ? 15.f : capture.view != Area::Reflection ? lab::sunsetDuration : 4.5f);
            setup.reflectionDoor = {std::clamp((setup.powerTime-.85f)*1.4f,0.f,1.f), true};
            if(scene.prismActive()) setup.prismDoor={1,true};
            if (scene.filterReceiverActive) {
                setup.filterDoor = {1.0f, true};
            }
            scene = lab::makeScene(setup);
        }
        if(capture.ending>=0){
            for(int i=0;i<(capture.sequence?312:1);++i){
                float t=capture.ending+i/24.f;
                setup.reboot=std::min(t/3,1.f);
                if(i==0 || t<=3) scene=lab::makeScene(setup);
                finale(renderer,scene,width,height,t);
                captureFrame(capture.sequence?capture.path+std::to_string(i)+".ppm":capture.path,width,height);
                if(glGetError()!=GL_NO_ERROR) throw std::runtime_error("Ending capture failed");
            }
            return;
        }
        if(capture.experiment){
            game.startExperiment();
            if(capture.view!=Area::Observation)
                while(game.area()!=capture.view) game.nextBench();
            scene=game.scene();
            optics=game.optics();
            renderer.grid=1;
        }
        drawFrame(renderer, scene, eye, camera, width, height, capture.sceneTime);
        if(capture.record) renderer.caption(width,height,int(capture.view),1,false,0);
        if(capture.panel || capture.dial!=Control::None){
            Interface ui{scene,optics,capture.view};
            ui.tuning=capture.dial==Control::BlueFilter || (capture.panel && capture.view==Area::Filter && capture.dial==Control::None);
            ui.rack=capture.experiment?game.rack():capture.view==Area::Core?setup.blueFilters:setup.filters;
            ui.active=ui.tuning?Control::None:capture.dial;
            if(ui.active!=Control::None) ui.target=optics[ui.active];
            ui.advanceHint=capture.hint;
            ui.settings=&prefs;
            if(capture.menu) ui.menu=5;
            ui.experiment=capture.experiment;
            if(!capture.experiment && capture.view==Area::Reflection && capture.elapsed>=0 && capture.elapsed<2.6f && scene.receiverActive)
                ui.unlockTime=capture.elapsed;
            ui.open=capture.view==Area::Reflection?setup.reflectionDoor.unlocked:
                    capture.view==Area::Filter?setup.filterDoor.unlocked:capture.view==Area::Prism?setup.prismDoor.unlocked:false;
            ui.eye=eye;
            ui.forward=camera.forward();
            ui.help=capture.help;
            ui.record=capture.record;
            ui.looking=!capture.record;
            hud.draw(width,height,ui);
        }
        if(capture.benchmark){
            for(int i=0;i<10;++i) drawFrame(renderer,scene,eye,camera,width,height,capture.sceneTime+i*.016f);
            glFinish();
            const double start=glfwGetTime();
            for(int i=0;i<capture.frames;++i) drawFrame(renderer,scene,eye,camera,width,height,capture.sceneTime+i*.016f);
            glFinish();
            std::cout << capture.frames << " frames, mean " << (glfwGetTime()-start)*1000/capture.frames << " ms" << std::endl;
        }
        captureFrame(capture.path, width, height);
        if (GLenum error = glGetError(); error != GL_NO_ERROR) {
            throw std::runtime_error("OpenGL error during capture: " + std::to_string(error));
        }
        std::cout << "Captured " << width << 'x' << height << " using "
                  << glGetString(GL_RENDERER) << " (OpenGL " << glGetString(GL_VERSION) << ")\n";
        return;
    }

    // Captures and benchmarks return above, without touching player data.
    const auto savePath=Profile::location();
    std::error_code ec;
    bool saveError=!prefs.load(savePath) && std::filesystem::exists(savePath,ec);
    auto persist=[&](){ saveError=!prefs.save(savePath); };
    renderer.effects=prefs.effects();
    if(capture.hd) prefs.resolution=2;
    glfwSetWindowSize(window,prefs.width(),prefs.height());
    bool campaign=!capture.startCore && !capture.startPrism;
    int entry=capture.startCore?4:capture.startPrism?3:prefs.unlocked;
    auto launch=[&](int stage){
        entry=stage;
        if(stage==4){ game.startCore(); camera={-70,6}; }
        else if(stage==3){ game.startPrism(); camera={-115,-6}; }
        else if(stage==2){ game.startFilter(); camera={-85,-6}; }
        else { game.reset(); camera=Camera{}; }
    };
    if(campaign && entry>1) launch(entry);
    if(campaign && prefs.finished) game.restoreEnding();
    int menu=-1;
    bool pauseKey=false,upKey=false,downKey=false,acceptKey=false;
    Laboratory other;
    Camera otherCamera;
    other.startExperiment();
    auto changeMode=[&](){
        std::swap(game,other);
        std::swap(camera,otherCamera);
    };
    if(capture.experiment) changeMode();
    bool modeDown=false,bankDown=false;
    sound::Player audio;
    Story story;
    story.played=campaign && prefs.finished;
    bool muteDown=false,replayDown=false,skipDown=false;
    bool& muted=prefs.muted;
    bool lessDown=false,moreDown=false;
    int& volume=prefs.volume;
    double scroll=0;
    glfwSetWindowUserPointer(window,&scroll);
    glfwSetScrollCallback(window,[](GLFWwindow* w,double,double y){
        *static_cast<double*>(glfwGetWindowUserPointer(w))+=y;
    });
    bool resetDeviceDown=false;
    bool powerKeys[3]{};
    bool plateKeys[5]{};
    bool guide=true,guideDown=false, hintDown=false, leftDown=false, rightDown=false;
    bool tuning = false;
    bool looking = false;
    bool mouseWasDown = false;
    bool escapeWasDown = false;
    bool rotateWasDown = false;
    bool resetWasDown = false;
    bool blockerWasDown = false;
    std::array<bool,5> effectKeys{};
    std::string lastTitle;
    double lastX = 0, lastY = 0;
    double lastTime = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        const double now = glfwGetTime();
        const float dt = static_cast<float>(std::min(now - lastTime, 0.05));
        lastTime = now;
        const bool mouseDown = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        const bool click=mouseDown && !mouseWasDown;
        mouseWasDown=mouseDown;
        const bool escape=pressed(window, GLFW_KEY_ESCAPE, escapeWasDown);
        const bool interact=pressed(window, GLFW_KEY_E, rotateWasDown);
        auto captureMouse=[&](bool active){
            looking=active;
            glfwSetInputMode(window,GLFW_CURSOR,active?GLFW_CURSOR_DISABLED:GLFW_CURSOR_NORMAL);
            glfwGetCursorPos(window,&lastX,&lastY);
        };
        bool resetDevice=pressed(window,GLFW_KEY_X,resetDeviceDown);
        const bool focused=glfwGetWindowAttrib(window,GLFW_FOCUSED)==GLFW_TRUE;
        const int oldVolume=volume;
        const bool oldMute=muted;
        if(pressed(window,GLFW_KEY_M,muteDown)) muted=!muted;
        if(pressed(window,GLFW_KEY_MINUS,lessDown)) volume=std::max(0,volume-1);
        if(pressed(window,GLFW_KEY_EQUAL,moreDown)){ volume=std::min(10,volume+1); muted=false; }
        if(oldVolume!=volume || oldMute!=muted) persist();
        bool replay=pressed(window,GLFW_KEY_F9,replayDown);
        bool skip=pressed(window,GLFW_KEY_SPACE,skipDown) || escape;
        bool wasPlaying=story.running();
        bool help=focused && !wasPlaying && glfwGetKey(window,GLFW_KEY_F1)==GLFW_PRESS;
        const int nudge=int(pressed(window,GLFW_KEY_RIGHT,rightDown))-int(pressed(window,GLFW_KEY_LEFT,leftDown));
        bool pause=pressed(window,GLFW_KEY_P,pauseKey);
        int select=int(pressed(window,GLFW_KEY_DOWN,downKey))-int(pressed(window,GLFW_KEY_UP,upKey));
        bool accept=pressed(window,GLFW_KEY_ENTER,acceptKey);
        if(menu>=0 || (pause && focused && !wasPlaying && !help)){
            if(menu<0) menu=0;
            else if(focused){
                menu=(menu+select+10)%10;
                if(pause || escape || (accept && menu==0)) menu=-1;
                else if(accept && menu>=1 && menu<=prefs.unlocked && !game.experimenting()){
                    launch(menu);
                    campaign=true;
                    story={};
                    tuning=false;
                    captureMouse(true);
                    audio.update(sound::listen(game,camera.forward()),0,-1,true);
                    menu=-1;
                }else if(menu>=5 && (nudge || accept)){
                    int step=nudge?nudge:1;
                    if(menu==5){
                        prefs.quality=(prefs.quality+step+3)%3;
                        renderer.effects=prefs.effects();
                    }else if(menu==6){
                        prefs.resolution=(prefs.resolution+step+3)%3;
                        glfwSetWindowSize(window,prefs.width(),prefs.height());
                    }else if(menu==7) prefs.sensitivity=std::clamp(prefs.sensitivity+step,1,8);
                    else if(menu==8) prefs.assist=!prefs.assist;
                    else { muted=false; volume=std::clamp(volume+step,0,10); }
                    persist();
                }
            }
            scroll=0;
            glfwGetCursorPos(window,&lastX,&lastY);
            if(menu>=0){
                int w,h;
                glfwGetFramebufferSize(window,&w,&h);
                if(w>0 && h>0){
                    drawFrame(renderer,game.scene(),game.eye(),camera,w,h,float(now));
                    Interface ui{game.scene(),game.optics(),game.area()};
                    ui.menu=menu; ui.settings=&prefs; ui.saveError=saveError;
                    ui.experiment=game.experimenting();
                    hud.draw(w,h,ui);
                    glfwSwapBuffers(window);
                }else glfwWaitEvents();
            }
            continue;
        }
        if(pressed(window,GLFW_KEY_H,guideDown)) guide=!guide;
        bool modeKey=pressed(window,GLFW_KEY_F8,modeDown);
        bool bankKey=pressed(window,GLFW_KEY_F10,bankDown);
        bool switched=false;
        if(focused && !help && !wasPlaying){
            if(modeKey || (game.experimenting() && replay)){
                game.finishAdjustment();
                tuning=false;
                if(modeKey) changeMode();
                else{
                    game.nextBench();
                    camera=game.area()==Area::Core?Camera{-70,6}:game.area()==Area::Prism?Camera{-115,-6}:
                           game.area()==Area::Filter?Camera{-85,-6}:Camera{};
                }
                replay=false;
                switched=true;
                captureMouse(true);
            }else if(game.experimenting() && bankKey) game.swapBank();
        }
        const bool hint=pressed(window,GLFW_KEY_G,hintDown);
        const bool fine=glfwGetKey(window,GLFW_KEY_LEFT_SHIFT)==GLFW_PRESS ||
                        glfwGetKey(window,GLFW_KEY_RIGHT_SHIFT)==GLFW_PRESS;
        int hover=-1;
        if(help){
            glfwGetCursorPos(window,&lastX,&lastY);
        }else if(wasPlaying){
            if(escape) captureMouse(false);
        }else if(game.active()!=Control::None){
            if(interact || escape || !focused || glfwGetKey(window,GLFW_KEY_ENTER)==GLFW_PRESS){
                game.finishAdjustment();
                captureMouse(focused && !escape);
            }else{
                double x,y;
                int w,h;
                glfwGetCursorPos(window,&x,&y);
                glfwGetWindowSize(window,&w,&h);
                float drag=mouseDown && !click ? float(x-lastX)/std::max(1,w)*2.f:0.f;
                game.adjust(drag,float(scroll)+nudge,mouseDown,fine);
                if(resetDevice) game.resetDevice();
            }
        }else if(tuning){
            if(!focused || escape || interact || glfwGetKey(window,GLFW_KEY_ENTER)==GLFW_PRESS){
                tuning=false;
                captureMouse(focused && !escape);
            } else {
                double x,y;
                int w,h;
                glfwGetCursorPos(window,&x,&y);
                glfwGetWindowSize(window,&w,&h);
                hover=SpectrumPanel::plateAt(w,h,x,y);
                int plate=click?hover:-1;
                for(int i=0;i<5;++i)
                    if(pressed(window,GLFW_KEY_1+i,plateKeys[i])) plate=i;
                if(plate>=0) game.changePlate(plate,camera.forward());
                if(glfwGetKey(window,GLFW_KEY_C)==GLFW_PRESS && game.rack()) game.changePlate(-1,camera.forward());
            }
        } else if(interact && (game.aimedControl(camera.forward())==Control::Filter ||
                               (game.aimedControl(camera.forward())==Control::BlueFilter && game.scene().charge<1))){
            tuning=true;
            captureMouse(false);
        } else {
            if(interact && game.beginAdjustment(camera.forward())) captureMouse(true);
            else if(escape) captureMouse(false);
            else if(!looking && click) captureMouse(true);
        }
        scroll=0;
        // Inspection preserves both the body and the real interaction ray.
        for(int i=0;i<3;++i)
            if(pressed(window,GLFW_KEY_1+i,powerKeys[i]) && game.area()==Area::Core && looking && !wasPlaying && !help)
                game.transfer(i,camera.forward());
        bool overview=game.active()==Control::None && !tuning && (game.area()==Area::Prism || game.area()==Area::Core) &&
                      glfwGetKey(window,GLFW_KEY_TAB)==GLFW_PRESS;
        if (looking && !help) {
            double x = 0, y = 0;
            glfwGetCursorPos(window, &x, &y);
            if(!wasPlaying && !overview && game.active()==Control::None){
                camera.yaw += static_cast<float>(x - lastX) * 0.13f*prefs.speed();
                camera.pitch = std::clamp(camera.pitch - static_cast<float>(y - lastY) * 0.13f*prefs.speed(), -85.0f, 85.0f);
            }
            lastX = x;
            lastY = y;
        }
        if (!help && !wasPlaying && !tuning && !overview && game.active()==Control::None && focused) {
            game.move(camera.movement(window, dt), camera.heading());
        }
        bool reset=pressed(window, GLFW_KEY_R, resetWasDown) && !help;
        if (reset) {
            if(tuning) captureMouse(focused);
            if(!game.experimenting()) story={};
            replay=false;
            tuning=false;
            overview=false;
            if(game.experimenting()){
                game.startExperiment();
                camera=Camera{};
            }else launch(entry);
        }

        if (pressed(window, GLFW_KEY_F2, blockerWasDown) && !wasPlaying) {
            game.toggleBlocker();
        }
        for(std::size_t i=0;i<effectKeys.size();++i)
            if(pressed(window,GLFW_KEY_F3+int(i),effectKeys[i])) renderer.effects[i]=!renderer.effects[i];
        game.updateDoors(focused && !help?dt:0.f);
        if(campaign && !game.experimenting()){
            int stage=game.prismUnlocked()?4:game.filterUnlocked()?3:game.reflectionUnlocked()?2:1;
            if(prefs.advance(stage,game.completed())) persist();
        }
        if(tuning && game.area()==Area::Core && game.scene().charge>=1){
            tuning=false;
            captureMouse(true);
        }
        if(!game.experimenting()) story.update(focused && !help?dt:0.f,game.area(),game.eye(),game.scene().charge>=1,game.completed(),skip,replay && !help);
        if(story.running() && !wasPlaying){
            if(game.active()!=Control::None) game.finishAdjustment();
            if(tuning){ tuning=false; captureMouse(focused); }
        }
        audio.update(sound::listen(game,camera.forward()),focused && !muted?volume*.1f:0.f,
                     focused?story.film:-1.f,reset || switched);
        renderer.grid=game.experimenting() || game.completed()?1.f:0.f;
        const Control control = game.aimedControl(camera.forward());
        std::string title=game.experimenting()?u8"光路重启    自由实验":story.running()?u8"光路重启    夜班尾声     空格跳过":u8"光路重启";
        if (title != lastTitle) {
            glfwSetWindowTitle(window, title.c_str());
            lastTitle = title;
        }

        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width > 0 && height > 0) {
            if(story.running()){
                finale(renderer,game.scene(),width,height,story.film);
                glfwSwapBuffers(window);
                continue;
            }
            View view{game.eye(),camera};
            Control active=game.active();
            if(tuning) view=game.area()==Area::Core?workView(Control::BlueFilter):View{monitorEye,monitorCamera};
            else if(active!=Control::None && glfwGetKey(window,GLFW_KEY_TAB)!=GLFW_PRESS)
                view=workView(active);
            else if(overview){
                if(game.area()==Area::Core) view={coreEye,coreCamera};
                else if(control==Control::Guide || game.eye().z< -46.f) view={guideEye,guideCamera};
                else view={galleryEye,galleryCamera};
            }
            drawFrame(renderer,game.scene(),view.eye,view.camera,width,height,float(now));
            Interface ui{game.scene(),game.optics(),game.area()};
            ui.settings=&prefs;
            ui.saveError=saveError;
            ui.open=game.area()==Area::Reflection?game.reflectionUnlocked():game.area()==Area::Filter?
                    game.filterUnlocked():game.area()==Area::Prism?game.prismUnlocked():game.completed();
            ui.focus=control;
            ui.active=active;
            ui.rack=game.rack();
            ui.tuning=tuning;
            ui.snapped=game.snapped();
            ui.precision=fine;
            ui.target=game.target();
            ui.advanceHint=hint && focused && !reset;
            ui.resetHints=reset || switched;
            ui.experiment=game.experimenting();
            ui.bankB=game.bankB();
            if(game.unlockedRoom()==game.area()) ui.unlockTime=game.unlockTime();
            ui.looking=looking;
            ui.overview=overview;
            ui.help=help;
            ui.guide=guide;
            ui.hover=hover;
            ui.blocker=game.blockerPresent();
            ui.volume=!audio.available()?-1:muted?0:volume;
            ui.eye=view.eye;
            ui.forward=view.camera.forward();
            bool clean=focused && !help && !tuning && glfwGetKey(window,GLFW_KEY_V)==GLFW_PRESS;
            ui.record=!clean && !ui.experiment && story.remaining>0 && !tuning && active==Control::None && !overview && !help;
            if(ui.record)
                renderer.caption(width,height,story.line,glm::smoothstep(0.f,.44f,std::min(story.remaining,5-story.remaining)),false,0);
            if(!clean) hud.draw(width,height,ui);
            glfwSwapBuffers(window);
        } else {
            glfwWaitEvents();
        }
    }
    glfwSetScrollCallback(window,nullptr);
    glfwSetWindowUserPointer(window,nullptr);
}

} // namespace

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

static std::filesystem::path executableFolder(const char* name)
{
#ifdef _WIN32
    std::vector<wchar_t> path(32768);
    const auto length=GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));
    if(length && length<path.size()) return std::filesystem::path(path.data()).parent_path();
#endif
    return std::filesystem::absolute(name).parent_path();
}

int main(int argc, char** argv)
{
    Capture capture;
    for (int i = 1; i < argc; ++i) {
        std::string argument = argv[i];
        if(argument=="--dial" && i+1<argc){
            std::string id=argv[++i];
            if(id=="mirror") capture.dial=Control::Mirror;
            else if(id=="relay") capture.dial=Control::Relay;
            else if(id=="filter") capture.dial=Control::FilterMirror;
            else if(id=="prism") capture.dial=Control::Prism;
            else if(id=="slit") capture.dial=Control::Slit;
            else if(id=="guide") capture.dial=Control::Guide;
            else if(id=="red") capture.dial=Control::Red;
            else if(id=="corner") capture.dial=Control::RedRelay;
            else if(id=="split") capture.dial=Control::GreenPrism;
            else if(id=="band") capture.dial=Control::GreenSlit;
            else if(id=="rack") capture.dial=Control::BlueFilter;
            else if(id=="green") capture.dial=Control::Green;
            else if(id=="blue") capture.dial=Control::Blue;
            else return 1;
            if(capture.dial>=Control::Red) capture.view=Area::Core;
            else if(capture.dial>=Control::Prism) capture.view=Area::Prism;
            else if(capture.dial!=Control::Mirror) capture.view=Area::Filter;
        }else if(argument=="--start-core"){
            capture.startCore=true;
            capture.view=Area::Core;
        }else if(argument=="--start-prism"){
            capture.startPrism=true;
            capture.view=Area::Prism;
        } else if(argument=="--manual"){
            capture.help=capture.panel=true;
        } else if(argument=="--record"){
            capture.record=true;
        } else if(argument=="--ending-sequence" || (argument=="--ending-frame" && i+1<argc)){
            capture.sequence=argument=="--ending-sequence";
            capture.ending=capture.sequence?0.f:float(std::atof(argv[++i]));
            if(!(capture.ending>=0 && capture.ending<Story::length)) return 1;
            capture.view=Area::Core;
            capture.solved=true;
        } else if (argument == "--capture" && i + 1 < argc) {
            capture.path = argv[++i];
        } else if (argument == "--solved") {
            capture.solved = true;
        } else if (argument == "--standby") {
            capture.solved = false;
        } else if (argument == "--blocked") {
            capture.blocker = true;
        } else if (argument == "--player-blocks") {
            capture.playerBlocks = true;
        } else if (argument == "--unaligned") {
            capture.unaligned = true;
        } else if (argument == "--half-open") {
            capture.elapsed=.85f+.5f/1.4f;
            capture.solved=true;
        } else if (argument == "--power-up") {
            capture.elapsed = .46f;
            capture.solved = true;
        } else if (argument == "--night") {
            capture.solved = true;
            capture.elapsed = lab::sunsetDuration;
        } else if (argument == "--view" && i + 1 < argc) {
            const std::string view = argv[++i];
            capture.guideView=view=="guide";
            capture.slitView=view=="slit";
            capture.prismClose=view=="prism-close";
            capture.mirrorCloseup = 0;
            capture.impact = view == "impact";
            capture.axial = view == "axial";
            capture.emitterView = view == "emitter";
            capture.receiverView = view == "receiver";
            capture.streetView = view == "street";
            capture.harbor=view=="harbor";
            capture.windowView = view == "window" || capture.harbor;
            capture.coreClose=view=="core-close";
            capture.bench=view=="lab-bench";
            capture.samples=view=="samples";
            capture.hall=view=="hall";
            capture.well=view=="well";
            capture.deskDetail=view=="worktop";
            capture.lockDetail=view=="lock";
            capture.gate=view=="door";
            capture.hatch=view=="service";
            capture.overhead=view=="ceiling";
            if(capture.deskDetail || capture.lockDetail || capture.bench || capture.gate || capture.hatch || capture.overhead) capture.view=Area::Reflection;
            else if(capture.samples) capture.view=Area::Filter;
            else if(view=="core" || capture.coreClose || capture.hall || capture.well) capture.view=Area::Core;
            else if(view=="prism" || capture.prismClose || capture.guideView || capture.slitView) capture.view=Area::Prism;
            else if (capture.impact) capture.view=Area::Filter;
            else if (capture.windowView || capture.streetView || capture.emitterView || capture.receiverView || capture.axial) capture.view = Area::Reflection;
            else if (view == "corridor") capture.view = Area::Observation;
            else if (view == "filter") capture.view = Area::Filter;
            else if (view == "reflection") capture.view = Area::Reflection;
            else if (view == "mirror" || view == "mirror-side") {
                capture.view = Area::Reflection;
                capture.mirrorCloseup = view == "mirror" ? 1 : 2;
            }
            else {
                std::cerr << "Unknown view: " << view << '\n';
                return 1;
            }
        } else if (argument == "--1080p") {
            capture.hd=true;
        } else if (argument == "--scene-time" && i+1<argc) {
            char* end=nullptr;
            const char* value=argv[++i];
            capture.sceneTime=std::strtof(value,&end);
            if(end==value || *end || !(capture.sceneTime>=0 && capture.sceneTime<=86400)) return 1;
        } else if(argument=="--menu"){
            capture.menu=capture.panel=true;
        } else if(argument=="--assist"){
            capture.assist=capture.panel=true;
        } else if(argument=="--quality" && i+1<argc){
            std::string preset=argv[++i];
            if(preset!="0" && preset!="1" && preset!="2") return 1;
            capture.quality=preset[0]-'0';
        } else if (argument == "--sandbox") {
            capture.experiment=true;
        } else if (argument == "--hint") {
            capture.hint=capture.panel=true;
        } else if (argument == "--soak") {
            capture.frames=3600;
            capture.benchmark=true;
        } else if (argument == "--benchmark") {
            capture.benchmark=true;
        } else if (argument == "--panel") {
            capture.panel=true;
        } else if (argument == "--filter" && i + 1 < argc) {
            const std::string color = argv[++i];
            if (color == "amber") capture.filter = FilterColor::Amber;
            else if (color == "blue") capture.filter = FilterColor::Blue;
            else if (color == "clear") capture.filter = FilterColor::Clear;
            else {
                std::cerr << "Unknown filter color: " << color << '\n';
                return 1;
            }
        } else {
            std::cerr << "Usage: LightPathReboot [--sandbox] [--start-prism|--start-core] [--capture preview.ppm [--solved] [--night|--power-up|--half-open] [--blocked]"
                         " [--view reflection|door|worktop|lock|service|ceiling|window|harbor|street|corridor|filter|mirror|mirror-side|emitter|receiver|impact|axial|prism|prism-close|slit|guide|core|core-close|lab-bench|samples|hall|well] [--panel] [--manual] [--dial mirror|relay|filter|prism|slit|guide|red|corner|split|band|green|blue|rack] [--menu] [--assist] [--quality 0|1|2] [--hint] [--scene-time seconds] [--benchmark|--soak] [--1080p] [--filter clear|amber|blue]"
                         " [--player-blocks] [--unaligned]]\n";
            return 1;
        }
    }

    glfwSetErrorCallback([](int code, const char* message) {
        std::cerr << "GLFW " << code << ": " << message << '\n';
    });
    if (!glfwInit()) {
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
    glfwWindowHint(GLFW_SAMPLES, 0);
    glfwWindowHint(GLFW_VISIBLE, capture.path.empty() ? GLFW_TRUE : GLFW_FALSE);
    GLFWwindow* window = glfwCreateWindow(capture.hd?1920:1280, capture.hd?1080:720, u8"光路重启", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    int result = 0;
    try {
        if (!gladLoadGL(glfwGetProcAddress) || !GLAD_GL_VERSION_3_3) {
            throw std::runtime_error("OpenGL 3.3 Core could not be loaded");
        }
        glfwSwapInterval(capture.path.empty() ? 1 : 0);
        run(window, capture, executableFolder(argv[0]));
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        result = 1;
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}
