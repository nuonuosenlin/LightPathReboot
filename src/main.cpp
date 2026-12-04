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

struct Camera {
    float yaw = -114.0f;
    float pitch = -3.0f;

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

void drawFrame(const Renderer& renderer, const Scene& scene, glm::vec3 eye,
               const Camera& camera, int width, int height)
{
    const auto projection = glm::perspective(glm::radians(54.0f), float(width) / float(height), 0.06f, 50.0f);
    const auto view = glm::lookAt(eye, eye + camera.forward(), up);
    renderer.draw(scene, projection * view, eye, width, height);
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

std::string windowTitle(const Laboratory& game, bool canRotate)
{
    std::string title = u8"光路重启 — ";
    if (game.completed()) {
        title += u8"第一关完成";
    } else if (canRotate) {
        title += u8"按 E 转动镜面";
    } else if (game.exitUnlocked()) {
        title += u8"出口已解锁，请穿过出口";
    } else {
        title += u8"走近并瞄准镜台，让光束照到接收器";
    }
    title += u8"   左键捕获视角 / WASD 移动 / R 重置";
    if (game.blockerPresent()) {
        title += u8"   F2 移除测试挡板";
    }
    return title;
}

void run(GLFWwindow* window, const std::string& capturePath, bool captureSolved, bool captureBlocked)
{
    Renderer renderer;
    renderer.initialize();
    Camera camera;
    Laboratory game;
    glEnable(GL_MULTISAMPLE);

    if (!capturePath.empty()) {
        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width <= 0 || height <= 0) {
            throw std::runtime_error("No framebuffer is available for capture");
        }
        if (captureSolved || captureBlocked) {
            const bool open = captureSolved && !captureBlocked;
            const float yaw = glm::radians(captureSolved ? lab::solutionAngleDegrees : -15.0f);
            const Scene preview = lab::makeScene(yaw, open ? 1.0f : 0.0f, open, captureBlocked);
            drawFrame(renderer, preview, game.eye(), camera, width, height);
        } else {
            drawFrame(renderer, game.scene(), game.eye(), camera, width, height);
        }
        captureFrame(capturePath, width, height);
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
            game.move(camera.movement(window, dt));
        }
        if (pressed(window, GLFW_KEY_R, resetWasDown)) {
            camera = Camera{};
            game.reset();
        }
        if (pressed(window, GLFW_KEY_E, rotateWasDown)) {
            game.rotateMirror(camera.forward());
        }
        if (pressed(window, GLFW_KEY_F2, blockerWasDown)) {
            game.toggleBlocker();
        }
        game.updateDoor(dt);
        const bool canRotate = game.canRotateMirror(camera.forward());
        std::string title = windowTitle(game, canRotate);
        if (title != lastTitle) {
            glfwSetWindowTitle(window, title.c_str());
            lastTitle = title;
        }

        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width > 0 && height > 0) {
            drawFrame(renderer, game.scene(), game.eye(), camera, width, height);
            drawCrosshair(width, height, canRotate);
            glfwSwapBuffers(window);
        } else {
            glfwWaitEvents();
        }
    }
}

} // namespace

int main(int argc, char** argv)
{
    std::string capturePath;
    bool captureSolved = false;
    bool captureBlocked = false;
    for (int i = 1; i < argc; ++i) {
        std::string argument = argv[i];
        if (argument == "--capture" && i + 1 < argc) {
            capturePath = argv[++i];
        } else if (argument == "--solved") {
            captureSolved = true;
        } else if (argument == "--standby") {
            captureSolved = false;
        } else if (argument == "--blocked") {
            captureBlocked = true;
        } else {
            std::cerr << "Usage: LightPathReboot [--capture preview.ppm [--solved] [--blocked]]\n";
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
    glfwWindowHint(GLFW_VISIBLE, capturePath.empty() ? GLFW_TRUE : GLFW_FALSE);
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
        glfwSwapInterval(capturePath.empty() ? 1 : 0);
        run(window, capturePath, captureSolved, captureBlocked);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        result = 1;
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}
