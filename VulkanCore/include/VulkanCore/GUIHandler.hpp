#pragma once

#include <glfw/glfw3.h>
#include <vulkan/vulkan.h>

class VulkanManager;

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
	#if defined(_WIN64) || defined(__x86_64__)
		uint8_t padding[7] = {};
	#else
		uint8_t padding[3] = {};
	#endif
};