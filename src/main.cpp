#include "laboratory.hpp"
#include "renderer.hpp"
#include "spectrum_panel.hpp"

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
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
    Area view = Area::Reflection;
    FilterColor filter = FilterColor::Clear;
    int mirrorCloseup = 0;
    bool windowView = false;
    bool streetView = false;
    float elapsed = -1.f;
    bool panel = false;
    bool benchmark = false;
    bool hd = false;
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

void drawFrame(Renderer& renderer, const Scene& scene, glm::vec3 eye,
               const Camera& camera, int width, int height, float time = 0)
{
    const auto projection = glm::perspective(glm::radians(54.0f), float(width) / float(height), 0.06f, 50.0f);
    const auto view = glm::lookAt(eye, eye + camera.forward(), up);
    renderer.draw(scene, projection * view, eye, width, height, time);
}

void drawCrosshair(int width, int height, bool canRotate)
{
    if (width < 18 || height < 18) {
        return;
    }
    const int x = width / 2;
    const int y = height / 2;
    glEnable(GL_SCISSOR_TEST);
    auto drawBar = [](int left, int bottom, int barWidth, int barHeight) {
        glScissor(left, bottom, barWidth, barHeight);
        glClear(GL_COLOR_BUFFER_BIT);
    };
    glClearColor(0.05f, 0.09f, 0.12f, 1.0f);
    drawBar(x - 8, y - 2, 16, 4);
    drawBar(x - 2, y - 8, 4, 16);
    if (canRotate) {
        glClearColor(0.22f, 0.9f, 0.96f, 1.0f);
    } else {
        glClearColor(0.88f, 0.93f, 0.96f, 1.0f);
    }
    drawBar(x - 7, y - 1, 14, 2);
    drawBar(x - 1, y - 7, 2, 14);
    glDisable(GL_SCISSOR_TEST);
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

std::string windowTitle(const Laboratory& game, Control control)
{
    std::string title = u8"光路重启 — ";
    if (game.completed()) {
        title += u8"两关通关";
    } else if (game.area() == Area::Filter) {
        if (game.filterUnlocked()) {
            title += u8"最终出口已解锁，请穿过门洞";
        } else if (control == Control::Relay) {
            title += u8"按 E 转动一号镜，将白光引向二号镜";
        } else if (control == Control::FilterMirror) {
            title += u8"按 E 转镜，将白光引向滤片";
        } else if (control == Control::Filter) {
            title += u8"按 E 打开 RGB 调色台";
        } else if (game.scene().filterSpot) {
            title += u8"光路已对准，靠近滤片调色";
        } else {
            title += u8"沿白光依次校准一号镜、二号镜和滤片";
        }

        title += u8" / 目标 琥珀色";
    } else if (game.area() == Area::Observation) {
        title += u8"高空连廊   沿灯带前进，从 02 号门右侧进入光谱实验室";
    } else if (control == Control::Mirror) {
        title += u8"按 E 转动镜面";
    } else if (game.reflectionUnlocked()) {
        title += u8"反射关出口已解锁，请进入高空连廊";
    } else {
        title += u8"走近并瞄准镜台，让光束照到接收器";
    }
    title += u8"   左键捕获视角 / WASD 移动 / R 重置";
    if (game.blockerPresent()) {
        title += u8"   F2 移除测试挡板";
    }
    return title;
}

void run(GLFWwindow* window, const Capture& capture, const std::filesystem::path& root)
{
    Renderer renderer;
    renderer.initialize(root / "assets" / "materials");
    Camera camera;
    Laboratory game;
    glEnable(GL_MULTISAMPLE);

    if (!capture.path.empty()) {
        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width <= 0 || height <= 0) {
            throw std::runtime_error("No framebuffer is available for capture");
        }
        lab::Setup setup;
        const bool firstSolved = capture.solved || capture.view != Area::Reflection || capture.mirrorCloseup != 0;
        setup.mirrorYaw = glm::radians(firstSolved ? lab::solutionAngleDegrees : lab::solutionAngleDefault);
        setup.filterMirrorYaw = glm::radians(capture.unaligned ? lab::filterMirrorDefaultDegrees
                                                              : lab::filterMirrorSolutionDegrees);
        setup.blockerPresent = capture.blocker;
        setup.relayYaw = glm::radians(lab::solutionAngleDegrees);
        if(capture.filter==FilterColor::Amber) setup.rgb=lab::amberTarget;
        if(capture.filter==FilterColor::Blue) setup.rgb={.1f,.4f,.94f};

        glm::vec3 eye = game.eye();
        if (capture.streetView) {
            eye={-7.50f,lab::eyeHeight,1.54f};
            camera={-145.f,-57.f};
        } else if (capture.windowView) {
            eye = {-5.5f, lab::eyeHeight, 2.2f};
            camera.yaw = -160.0f;
            camera.pitch = 2.0f;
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
        if (capture.playerBlocks) {
            setup.player = PlayerPose{capture.view == Area::Reflection
                ? glm::vec3{0.31f, lab::eyeHeight, -3.1f}
                : glm::vec3{4.72f, lab::eyeHeight, -25.15f}, glm::radians(15.0f)};
        }
        Scene scene = lab::makeScene(setup);
        if (scene.receiverActive) {
            setup.powerTime = capture.elapsed >= 0 ? capture.elapsed :
                (capture.view == Area::Observation ? 15.f : capture.view == Area::Filter ? lab::sunsetDuration : 4.5f);
            setup.reflectionDoor = {std::clamp((setup.powerTime-.85f)*1.4f,0.f,1.f), true};
            if (scene.filterReceiverActive) {
                setup.filterDoor = {1.0f, true};
            }
            scene = lab::makeScene(setup);
        }
        drawFrame(renderer, scene, eye, camera, width, height);
        if(capture.panel) SpectrumPanel{}.draw(width,height,setup.rgb,scene.filterSpot.has_value(),scene.filterReceiverActive);
        if(capture.benchmark){
            for(int i=0;i<10;++i) drawFrame(renderer,scene,eye,camera,width,height,i*.016f);
            glFinish();
            const double start=glfwGetTime();
            for(int i=0;i<90;++i) drawFrame(renderer,scene,eye,camera,width,height,i*.016f);
            glFinish();
            std::cout << "90 frames, mean " << (glfwGetTime()-start)*1000/90 << " ms" << std::endl;
        }
        captureFrame(capture.path, width, height);
        if (GLenum error = glGetError(); error != GL_NO_ERROR) {
            throw std::runtime_error("OpenGL error during capture: " + std::to_string(error));
        }
        std::cout << "Captured " << width << 'x' << height << " using "
                  << glGetString(GL_RENDERER) << " (OpenGL " << glGetString(GL_VERSION) << ")\n";
        return;
    }

    SpectrumPanel panel;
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
        if(tuning){
            if(escape || interact || glfwGetKey(window,GLFW_KEY_ENTER)==GLFW_PRESS){
                tuning=false;
                panel.drag=-1;
                captureMouse(!escape);
            } else {
                double x,y;
                int w,h;
                glfwGetCursorPos(window,&x,&y);
                glfwGetWindowSize(window,&w,&h);
                game.setRGB(panel.update(w,h,x,y,click,mouseDown,game.rgb()));
                if(glfwGetKey(window,GLFW_KEY_C)==GLFW_PRESS) game.setRGB(glm::vec3(1));
            }
        } else if(interact && game.aimedControl(camera.forward())==Control::Filter){
            tuning=true;
            captureMouse(false);
        } else {
            if(interact) game.interact(camera.forward());
            if(escape) captureMouse(false);
            else if(!looking && click) captureMouse(true);
        }
        if (looking) {
            double x = 0, y = 0;
            glfwGetCursorPos(window, &x, &y);
            camera.yaw += static_cast<float>(x - lastX) * 0.13f;
            camera.pitch = std::clamp(camera.pitch - static_cast<float>(y - lastY) * 0.13f, -85.0f, 85.0f);
            lastX = x;
            lastY = y;
        }
        if (!tuning && glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE) {
            game.move(camera.movement(window, dt), camera.heading());
        }
        if (pressed(window, GLFW_KEY_R, resetWasDown)) {
            tuning=false;
            panel.drag=-1;
            camera = Camera{};
            game.reset();
        }

        if (pressed(window, GLFW_KEY_F2, blockerWasDown)) {
            game.toggleBlocker();
        }
        for(std::size_t i=0;i<effectKeys.size();++i)
            if(pressed(window,GLFW_KEY_F3+int(i),effectKeys[i])) renderer.effects[i]=!renderer.effects[i];
        game.updateDoors(dt);
        const Control control = game.aimedControl(camera.forward());
        std::string title = tuning ? u8"光谱实验室   拖动 RGB 滑块匹配琥珀色，短线标出目标值   E 完成 / C 清空 / Esc 退出面板" : windowTitle(game, control);
        if (title != lastTitle) {
            glfwSetWindowTitle(window, title.c_str());
            lastTitle = title;
        }

        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width > 0 && height > 0) {
            drawFrame(renderer, game.scene(), tuning ? monitorEye : game.eye(),
                      tuning ? monitorCamera : camera, width, height, static_cast<float>(now));
            if(tuning) panel.draw(width,height,game.rgb(),game.scene().filterSpot.has_value(),game.scene().filterReceiverActive);
            else drawCrosshair(width, height, control != Control::None);
            glfwSwapBuffers(window);
        } else {
            glfwWaitEvents();
        }
    }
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
        if (argument == "--capture" && i + 1 < argc) {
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
        } else if (argument == "--power-up") {
            capture.elapsed = .46f;
            capture.solved = true;
        } else if (argument == "--night") {
            capture.solved = true;
            capture.elapsed = lab::sunsetDuration;
        } else if (argument == "--view" && i + 1 < argc) {
            const std::string view = argv[++i];
            capture.mirrorCloseup = 0;
            capture.streetView = view == "street";
            capture.windowView = view == "window";
            if (capture.windowView || capture.streetView) capture.view = Area::Reflection;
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
            std::cerr << "Usage: LightPathReboot [--capture preview.ppm [--solved] [--night|--power-up] [--blocked]"
                         " [--view reflection|window|street|corridor|filter|mirror|mirror-side] [--panel] [--benchmark] [--1080p] [--filter clear|amber|blue]"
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
