#include "VulkanApp.hpp"
#include "WindowManager.hpp"

#include <iostream>
#include <string>

int main() {
    VulkanApp app;
    WindowManager windowManager;

    std::string title = "Vulkan Renderer";

    //Initializes window and vulkan
    windowManager.initWindow(title.c_str());
    app.init(windowManager.getWindowRef());

    int frames = 0;
    double fpsTime = 0.0f;
    double currTime = 0, prevTime = 0, dt = 0;
    while (!windowManager.shouldCloseWindow()) {
        windowManager.pollWindowEvents();

        app.drawFrame(static_cast<float>(dt));

        currTime = glfwGetTime();
        dt = (currTime - prevTime) * 1000.0f;

        frames++;
        fpsTime += dt;
        if (fpsTime >= 1000.0f) {
            glfwSetWindowTitle(windowManager.getWindowRef(), (title + " - FPS: " + std::to_string(frames)).c_str());
            fpsTime = 0.0f;
            frames = 0;
        }

        prevTime = currTime;
    }

    return 0;
}