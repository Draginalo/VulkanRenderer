#pragma once

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <vulkan/vulkan.h>

#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>

#include <iostream>
#include <vector>
#include <set>
#include <algorithm>
#include <string>

#include "Pipelines/GraphicsPipeline.hpp"
#include "Pipelines/ComputePipeline.hpp"
#include "Mesh/BufferDrawer.hpp"
#include "UniformDescriptorHandlers/UniformDescriptorManager.hpp"
#include "UniformDescriptorHandlers/UniformDescriptors/UniformBufferDescriptor.hpp"
#include "UniformDescriptorHandlers/UniformDescriptors/UniformImageDescriptor.hpp"
#include "GameObject.hpp"
#include "RenderGraph.hpp"
#include "PhysicalDeviceManager.hpp"
#include "GUIHandler.hpp"

#ifdef NDEBUG
	const bool enableValidationLayers = false;
#else 
	const bool enableValidationLayers = true;
#endif

VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
	VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
	VkDebugUtilsMessageTypeFlagsEXT messageType,
	const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
	void* pUserData);

enum Scene
{
	PARTICLES,
	MODEL
};

struct SceneData 
{
	const char* name = "";
	std::vector<DrawableData> sceneGameObjects = {};
	Scene sceneType = {};
	bool selected = false;

	//Explicit padding for compiler warning
	uint8_t padding[3] = {};
};

class VulkanManager {
public:
	enum DrawResult
	{
		SUCCESS,
		FAILED,
		NEED_TO_RELOAD
	};

	using UpdateGUICallback = std::function<void()>;

	bool initVulkan(GLFWwindow* window, uint32_t maxFramesInFlight);
	bool recordCommandBuffers(uint32_t currFrame, uint32_t imageIndex);
	DrawResult drawFrame();
	void markFramebuffersResized();
	bool createImageResources(const VkImageCreateInfo& imageCreateInfo, VkImageAspectFlags aspectFlags, VkImage& image, 
		VkImageView& imageView, VkDeviceMemory& imageMemory);
	bool createTextureResources(const char* path, VkImage& textureImage, VkImageView& textureImageView, VkSampler& textureSampler,
		VkDeviceMemory& textureImageMemory);

	//Returns handle to created descriptor set
	uint32_t createDescriptorSet();

	//Returns handle to created descriptor
	uint32_t addDescriptor(uint32_t descriptorSetHandle, UniformBufferDescriptor& descriptor);
	uint32_t addDescriptor(uint32_t descriptorSetHandle, UniformImageDescriptor& descriptor);

	VkFormat findDepthFormat();
	bool loadMeshFromFile(const char* path, Mesh& mesh);
	bool loadShaderModule(const char* path, VkShaderModule& module);
	bool loadDescriptorSets(uint32_t framesInFlight);
	void setUpdateGUICallback(UpdateGUICallback callback);

	//Getters
	VkInstance getInstance() const;
	VkDevice getLogicalDevice() const;
	VkSurfaceKHR getSurface() const;
	UniformDescriptorManager& getUniformDescriptorManager(); //DEV GET RID OF THIS LATER
	RenderGraph& getRenderGraph(); //TODO: Look into adding a better way to avoid this non const return
	const PhysicalDeviceManager& getPhysicalDeviceManager() const;
	VkPhysicalDevice getPhysicalDevice() const;
	VkFormat getSwapChainImageFormat() const;
	const VkExtent2D getSwapChainExtent() const;
	const std::vector<VkImageView>& VulkanManager::getSwapChainImageViews() const;
	VkQueue getGraphicsQueue() const;
	bool getUsingDynamicRendering() const;
	void setUsingDynamicRendering(bool usingDynamicRendering);

	//DEV GET RID OF THIS LATER

	VulkanManager() = default;
	VulkanManager(const VulkanManager&) = default;
	~VulkanManager();
	VulkanManager& operator=(VulkanManager&& other) = delete;
	VulkanManager& operator=(const VulkanManager& other) = delete;
private:
	bool createInstance();
	bool cleanupVulkan();
	bool createSurface(GLFWwindow* window);

	//Extensions
	std::vector<const char*> getRequiredExtensions();
	void registerExtensionFunctions(VkInstance instance);

	//Debuging
	bool hasValidationLayerSupport();
	bool setUpDebugMessenger();
	void populateDebugMessangerInfo(VkDebugUtilsMessengerCreateInfoEXT& debugMessengerInfo);
	VkResult CreateDebugUtilsMessengerEXT(VkInstance instance, const VkDebugUtilsMessengerCreateInfoEXT* pCreateInfo,
		const VkAllocationCallbacks* pAlloator, VkDebugUtilsMessengerEXT* pDebugMessenger);
	void DestroyDebugUtilsMessengerEXT(VkInstance instance, VkDebugUtilsMessengerEXT debugMessenger,
		const VkAllocationCallbacks* pAllocator);

	//Physical device querying
	VkFormat findSupportedFormat(const std::vector<VkFormat>& candidates, VkImageTiling tiling, 
		VkFormatFeatureFlags features) const;
	bool hasStencilComponent(VkFormat format);

	//Logical device
	bool createLogicalDevice();

	//Swapchain
	VkSurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR> availableFormats);
	VkPresentModeKHR chooseSwapPresentMode(const std::vector<VkPresentModeKHR> availablePresentModes);
	VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities, GLFWwindow* window);
	bool createSwapChain(GLFWwindow* window);
	bool createSwapChainImageViews();
	bool recreateSwapChain();
	void cleanupSwapChain();
	

	//Command buffers
	bool createCommandPool();
	bool createCommandBuffers();

	//Syncronization
	void handleInjectPipelineMemoryBarriers(VkCommandBuffer commandBuffer, Pipeline* sourcePipeline);
	bool createSyncObjects();

	//Buffers
	bool createAndFillBuffer(VkBuffer& dstBuffer, VkDeviceMemory& dstBuffMem, const void* srcData, VkDeviceSize size,
		VkBufferUsageFlags usage, VkMemoryPropertyFlagBits memProps);
	bool copyBuffer(VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size);
	bool beginSingleTimeCommandBuffer(VkCommandBuffer& cmdBufferHandle);
	bool submitSingleTimeCommandBuffer();
	bool createTextureImage(VkImage& textureImage, VkDeviceMemory& textureImageMemory, const char* imageFilename, 
		uint32_t& mipLevels);

	UniformDescriptorManager mUniformDescriptorManager{};

	PhysicalDeviceManager mPhysicalDeviceManager;

	VkDebugUtilsMessengerEXT mDebugMessanger{};

	GUIHandler mGUIHandler;

	VkCommandPool mCommandPool = VK_NULL_HANDLE;
	VkCommandBuffer mSingleUseCommandBuffer{};

	VkSurfaceKHR mSurface = VK_NULL_HANDLE;
	VkSwapchainKHR mSwapChain = VK_NULL_HANDLE;

	RenderGraph mActiveRenderGraph{};

	//Rendering semaphores and fences
	std::vector<VkSemaphore> mImageAvailableSemaphores{};
	std::vector<VkSemaphore> mRenderFinishedSemaphores{};
	std::vector<VkFence> mWhileRenderingFences{};

	std::vector<VkImage> mSwapChainImages{};
	std::vector<VkImageView> mSwapChainImageViews{};

	std::vector<VkCommandBuffer> mCommandBuffers{};
	std::vector<VkCommandBuffer> mCompCommandBuffers{};

	std::vector<const char*> mRequiredDeviceExtension = {
		VK_KHR_SWAPCHAIN_EXTENSION_NAME,
		VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME,
		VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME,
		VK_KHR_DEPTH_STENCIL_RESOLVE_EXTENSION_NAME,
		VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME
	};

	std::vector<const char*> mValidationLayers = {};

	VkInstance mInstance = VK_NULL_HANDLE;
	VkDevice mLogicalDevice = VK_NULL_HANDLE;

	//Queue data
	VkQueue mGraphicsQueue = VK_NULL_HANDLE;
	VkQueue mComputeQueue = VK_NULL_HANDLE;
	VkQueue mPresentQueue = VK_NULL_HANDLE;

	//Function pointers for additional feature functions
	void(__stdcall* fpCmdBeginRenderingKHR)(VkCommandBuffer, const VkRenderingInfo*) {};
	void(__stdcall* fpCmdEndRenderingKHR)(VkCommandBuffer) {};
	void(__stdcall* fpCmdPipelineBarrier2)(VkCommandBuffer, const VkDependencyInfo*) {};
	UpdateGUICallback mUpdateGUICallback;

	GLFWwindow* mpWindow = nullptr;

	VkExtent2D mSwapChainImageExtent{};
	VkFormat mSwapChainImageFormat{};

	uint32_t mMaxFramesInFlight;

	uint32_t mCurrentFrame = 0;

	bool mRenderingParticles = true;
	bool mFramebuffersResized = false;
	bool mUsingDynamicRendering = false;

	//Extra padding for x64 since x64 does not align to 16 but x86 does
	#if defined(_WIN64) || defined(__x86_64__)
		#if (defined(_DEBUG))
		uint8_t padding[1]{};
		#else
			uint8_t padding[6]{}; //Contributed by RenderGraph vector member
		#endif
	#else
		#if (defined(_DEBUG))
			uint8_t padding[10]{};
		#else
			uint8_t padding[14]{}; //Contributed by RenderGraph and UniformDescriptorManager vector member
		#endif
	#endif
};

void framebufferResizeCallback(GLFWwindow* window, int width, int height) noexcept;