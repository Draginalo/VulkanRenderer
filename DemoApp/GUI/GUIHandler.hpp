#pragma once

#include <glfw/glfw3.h>
#include "VulkanCore/VulkanManager.hpp"

class GUIHandler {
public:
	void initImGUI(GLFWwindow* window, VulkanManager* vulkanManager);
	void checkGUI_State(GLFWwindow* window, VulkanManager* vulkanManager);
	void cleanupGUI();

	bool* getReloadGUI_Flag();
private:
	VkDescriptorPool mImGuiDescriptorPool = VK_NULL_HANDLE;
	VkDevice mOwningDevice;
	bool mNeedToReloadGUI = false;

	//Explicit padding for compiler warning
	uint8_t padding[7] = {};
};