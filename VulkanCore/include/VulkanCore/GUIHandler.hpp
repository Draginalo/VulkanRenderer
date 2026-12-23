#pragma once

#include <glfw/glfw3.h>
#include <vulkan/vulkan.h>
#include <vector>

class VulkanManager;

class GUIHandler {
public:
	void init(GLFWwindow* window, const VulkanManager* vulkanManager);
	void initImGUI(GLFWwindow* window, const VulkanManager* vulkanManager);
	void allocateGUIResources(const VulkanManager* vulkanManager);
	bool createGUIRenderPassData(VkDevice logicalDevice, VkFormat colorFormat, VkExtent2D renderExtent,
		const std::vector<VkImageView>& swapChainImageViews);
	void reloadGUI(GLFWwindow* window, const VulkanManager* vulkanManager);
	void changeGUIRenderExtent(VkExtent2D extent, VkDevice logicalDevice, const std::vector<VkImageView>& swapChainImageViews);
	void shutDownGUI();
	void cleanupGUI();

	void renderGUI(VkCommandBuffer commandBuffer, uint32_t framebufferIndex, VkExtent2D renderExtent);
	void renderGUI_DynamicRender(VkCommandBuffer commandBuffer, VkExtent2D renderExtent, VkImageView dtsImageView,
		void(__stdcall* fpCmdBeginRenderingKHR)(VkCommandBuffer, const VkRenderingInfo*),
		void(__stdcall* fpCmdEndRenderingKHR)(VkCommandBuffer));
private:
	VkRenderPass mImGUIRenderPass;
	VkDescriptorPool mImGuiDescriptorPool = VK_NULL_HANDLE;
	std::vector<VkFramebuffer> mImGUIFramebuffers;
	VkDevice mOwningDevice;
	
	//Explicit padding for compiler warning
	#if defined(_WIN64) || defined(__x86_64__)
		uint8_t padding[8] = {};
	#else
		#if (defined(_DEBUG))
			uint8_t padding[4]{};
		#else
			//uint8_t padding[14]{}; 
		#endif
	#endif
};