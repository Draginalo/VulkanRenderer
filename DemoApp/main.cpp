#include "VulkanApp.hpp"
#include "WindowManager.hpp"

#include <iostream>

int main() {
    VulkanApp app;
    WindowManager windowManager;

    //Initializes window and vulkan
    windowManager.initWindow();
    app.init(windowManager.getWindowRef());

    double currTime = 0, prevTime = 0, dt = 0;
    while (!windowManager.shouldCloseWindow()) {
        windowManager.pollWindowEvents();

        app.drawFrame(static_cast<float>(dt));

        currTime = glfwGetTime();
        dt = (currTime - prevTime) * 1000.0f;
        prevTime = currTime;
    }

    return 0;
}