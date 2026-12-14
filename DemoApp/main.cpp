#include "VulkanCore/VulkanManager.hpp"
#include "WindowManager.hpp"

#include <iostream>

int main() {
    VulkanManager vulkanManager;
    WindowManager windowManager;

    //Initializes window and vulkan
    windowManager.initWindow();
    vulkanManager.initVulkan(windowManager.getWindowRef());

    double currTime = 0, prevTime = 0, dt = 0;
    while (!windowManager.shouldCloseWindow()) {
        windowManager.pollWindowEvents();

        vulkanManager.drawFrame(windowManager.getWindowRef(), static_cast<float>(dt));

        currTime = glfwGetTime();
        dt = (currTime - prevTime) * 1000.0f;
        prevTime = currTime;
    }

    return 0;
}