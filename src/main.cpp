#include "laboratory.hpp"
#include "renderer.hpp"

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <fstream>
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
    bool solved = false;
    bool blocker = false;
    bool playerBlocks = false;
    bool unaligned = false;
    int portrait = 0;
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

const char* filterLabel(FilterColor color)
{
    switch (color) {
    case FilterColor::Amber: return u8"琥珀色";
    case FilterColor::Blue: return u8"蓝色";
    default: return u8"透明";
    }
}

std::string windowTitle(const Laboratory& game, Control control)
{
    std::string title = u8"光路重启 — ";
    if (game.completed()) {
        title += u8"两关通关";
    } else if (game.area() == Area::Filter) {
        if (game.filterUnlocked()) {
            title += u8"最终出口已解锁，请穿过门洞";
        } else if (control == Control::FilterMirror) {
            title += u8"按 E 转镜，将白光引向滤片";
        } else if (control == Control::Filter) {
            title += u8"按 E 切换滤片";
        } else if (game.scene().filterSpot) {
            title += u8"光路已对准，走近滤片切换颜色";
        } else {
            title += u8"转动镜面，将白光引向滤片";
        }
        title += u8"   当前 ";
        title += filterLabel(game.filterColor());
        title += u8" / 目标 琥珀色";
    } else if (game.area() == Area::Observation) {
        title += u8"观察走廊   从左侧窗户观察滤色实验室，沿右侧入口前进";
    } else if (control == Control::Mirror) {
        title += u8"按 E 转动镜面";
    } else if (game.reflectionUnlocked()) {
        title += u8"反射关出口已解锁，请进入观察走廊";
    } else {
        title += u8"走近并瞄准镜台，让光束照到接收器";
    }
    title += u8"   左键捕获视角 / WASD 移动 / R 重置";
    if (game.blockerPresent()) {
        title += u8"   F2 移除测试挡板";
    }
    return title;
}

void run(GLFWwindow* window, const Capture& capture)
{
    Renderer renderer;
    renderer.initialize();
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
        setup.filterColor = capture.filter;

        glm::vec3 eye = game.eye();
        if (capture.windowView) {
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
            eye = {2.62f, lab::eyeHeight, -12.50f};
            camera.yaw = -87.0f;
        } else if (capture.view == Area::Filter) {
            eye = {3.16f, 2.31f, -14.88f};
            camera.yaw = -91.0f;
            camera.pitch = -12.0f;
        }
        if (capture.playerBlocks) {
            setup.player = PlayerPose{capture.view == Area::Reflection
                ? glm::vec3{0.31f, lab::eyeHeight, -3.1f}
                : glm::vec3{4.72f, lab::eyeHeight, -19.15f}, glm::radians(15.0f)};
        }
        if (capture.portrait != 0) {
            const float angle = glm::radians(90.0f + 45.0f * static_cast<float>(capture.portrait - 1));
            const glm::vec3 feet{0.31f, 0.0f, -3.1f};
            setup.player = PlayerPose{feet + glm::vec3{0.0f, lab::eyeHeight, 0.0f}, 0.0f};
            const bool closeup = capture.portrait == 6;
            const float distance = capture.portrait == 5 ? 3.10f : (closeup ? 0.78f : 1.90f);
            const float height = closeup ? 1.560f : 1.150f;
            eye = feet + glm::vec3{glm::cos(angle) * distance, height, glm::sin(angle) * distance};
            const glm::vec3 target = feet + glm::vec3{0.0f, closeup ? 1.560f : 1.050f, 0.0f};
            const glm::vec3 toTarget = target - eye;
            camera.yaw = glm::degrees(glm::atan(toTarget.z, toTarget.x));
            camera.pitch = glm::degrees(glm::asin(glm::normalize(toTarget).y));
        }
        Scene scene = lab::makeScene(setup);
        if (scene.receiverActive) {
            setup.reflectionDoor = {1.0f, true};
            if (scene.filterReceiverActive) {
                setup.filterDoor = {1.0f, true};
            }
            scene = lab::makeScene(setup);
        }
        drawFrame(renderer, scene, eye, camera, width, height);
        captureFrame(capture.path, width, height);
        if (GLenum error = glGetError(); error != GL_NO_ERROR) {
            throw std::runtime_error("OpenGL error during capture: " + std::to_string(error));
        }
        std::cout << "Captured " << width << 'x' << height << " using "
                  << glGetString(GL_RENDERER) << " (OpenGL " << glGetString(GL_VERSION) << ")\n";
        return;
    }

    bool looking = false;
    bool mouseWasDown = false;
    bool escapeWasDown = false;
    bool rotateWasDown = false;
    bool resetWasDown = false;
    bool blockerWasDown = false;
    std::string lastTitle;
    double lastX = 0, lastY = 0;
    double lastTime = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        const double now = glfwGetTime();
        const float dt = static_cast<float>(std::min(now - lastTime, 0.05));
        lastTime = now;
        const bool mouseDown = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        if (!looking && mouseDown && !mouseWasDown) {
            looking = true;
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
            glfwGetCursorPos(window, &lastX, &lastY);
        }
        mouseWasDown = mouseDown;
        if (pressed(window, GLFW_KEY_ESCAPE, escapeWasDown) && looking) {
            looking = false;
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        }
        if (looking) {
            double x = 0, y = 0;
            glfwGetCursorPos(window, &x, &y);
            camera.yaw += static_cast<float>(x - lastX) * 0.13f;
            camera.pitch = std::clamp(camera.pitch - static_cast<float>(y - lastY) * 0.13f, -85.0f, 85.0f);
            lastX = x;
            lastY = y;
        }
        if (glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE) {
            game.move(camera.movement(window, dt), camera.heading());
        }
        if (pressed(window, GLFW_KEY_R, resetWasDown)) {
            camera = Camera{};
            game.reset();
        }
        if (pressed(window, GLFW_KEY_E, rotateWasDown)) {
            game.interact(camera.forward());
        }
        if (pressed(window, GLFW_KEY_F2, blockerWasDown)) {
            game.toggleBlocker();
        }
        game.updateDoors(dt);
        const Control control = game.aimedControl(camera.forward());
        std::string title = windowTitle(game, control);
        if (title != lastTitle) {
            glfwSetWindowTitle(window, title.c_str());
            lastTitle = title;
        }

        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width > 0 && height > 0) {
            drawFrame(renderer, game.scene(), game.eye(), camera, width, height, static_cast<float>(now));
            drawCrosshair(width, height, control != Control::None);
            glfwSwapBuffers(window);
        } else {
            glfwWaitEvents();
        }
    }
}

} // namespace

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
        } else if (argument == "--portrait" && i + 1 < argc) {
            capture.portrait = std::atoi(argv[++i]);
        } else if (argument == "--view" && i + 1 < argc) {
            const std::string view = argv[++i];
            capture.mirrorCloseup = 0;
            capture.windowView = view == "window";
            if (capture.windowView) capture.view = Area::Reflection;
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
            std::cerr << "Usage: LightPathReboot [--capture preview.ppm [--solved] [--blocked]"
                         " [--view reflection|window|corridor|filter|mirror|mirror-side] [--filter clear|amber|blue]"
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
    glfwWindowHint(GLFW_SAMPLES, 4);
    glfwWindowHint(GLFW_VISIBLE, capture.path.empty() ? GLFW_TRUE : GLFW_FALSE);
    GLFWwindow* window = glfwCreateWindow(1280, 720, u8"光路重启", nullptr, nullptr);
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
        run(window, capture);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        result = 1;
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}
