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
#include "Mesh/Mesh3D.hpp"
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
	bool initVulkan(GLFWwindow* window);
	bool drawFrame(GLFWwindow* window, float dt);
	void markFramebuffersResized();
	void updateGUI();
	void renderGUI(VkCommandBuffer commandBuffer, uint32_t framebufferIndex);
	void renderGUI_DynamicRender(VkCommandBuffer commandBuffer, uint32_t imageIndex);

	//Getters
	VkInstance getInstance() const;
	VkDevice getLogicalDevice() const;
	VkSurfaceKHR getSurface() const;
	const PhysicalDeviceManager& getPhysicalDeviceManager() const;
	const VkFormat* getSwapChainImageFormatRef() const;
	VkFormat getDepthFormat() const;
	VkSampleCountFlagBits getMSAA_Samples() const;
	VkQueue getGraphicsQueue() const;
	VkRenderPass getGUIRenderPass() const;
	bool getUsingDynamicRendering() const;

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
	VkFormat findDepthFormat();
	bool hasStencilComponent(VkFormat format);

	//Logical device
	bool createLogicalDevice();

	//Swapchain
	VkSurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR> availableFormats);
	VkPresentModeKHR chooseSwapPresentMode(const std::vector<VkPresentModeKHR> availablePresentModes);
	VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities, GLFWwindow* window);
	bool createSwapChain(GLFWwindow* window);
	bool recreateSwapChain(GLFWwindow* window);
	void cleanupSwapChain();

	//Image creation
	bool createSwapChainImageViews();
	bool createDepthResources();
	bool createMSAA_ColorResources();

	//Command buffers
	bool createCommandPool();
	bool createCommandBuffers();

	//Syncronization
	void handleInjectPipelineMemoryBarriers(VkCommandBuffer commandBuffer, Pipeline* sourcePipeline);
	bool createSyncObjects();

	//Misc
	void handlePipelineChanges(bool* needToReloadGUI_Flag, GLFWwindow* window);
	void initGUI(GLFWwindow* window);
	bool createGUIRenderPassData();


	ModelViewProjectionUniformObject mMVP_UniformObject{};

	UniformDescriptorManager mUniformDescriptorManager{};

	Mesh3D mHouseMesh{};

	PhysicalDeviceManager mPhysicalDeviceManager;

	VkDebugUtilsMessengerEXT mDebugMessanger{};

	//Main depth attachment data
	VkImage mDepthImage = VK_NULL_HANDLE;
	VkDeviceMemory mDepthMemory = VK_NULL_HANDLE;
	VkImageView mDepthImageView = VK_NULL_HANDLE;

	//Main color attachment for MSAA
	VkImage mMSAA_ColorImage = VK_NULL_HANDLE;
	VkDeviceMemory mMSAA_ColorhMemory = VK_NULL_HANDLE;
	VkImageView mMSAA_ColorImageView = VK_NULL_HANDLE;

	VkCommandPool mCommandPool = VK_NULL_HANDLE;

	VkSurfaceKHR mSurface = VK_NULL_HANDLE;
	VkSwapchainKHR mSwapChain = VK_NULL_HANDLE;

	//Main texture image data
	VkImage mTextureImage = VK_NULL_HANDLE;
	VkImageView mTextureImageView = VK_NULL_HANDLE;
	VkDeviceMemory mTextureMemory = VK_NULL_HANDLE;
	VkSampler mTextureSampler = VK_NULL_HANDLE;

	BufferDrawer mParticleDrawer{};

	RenderGraph mActiveRenderGraph{};

	SceneData mSelectedScene{};

	GameObject mHouseGameObject{};

	//Scene data for managing which scenes to render
	std::vector<SceneData> mScenes{};

	std::vector<GraphicsPipeline> mGraphicsPipelineStorageList{};
	std::vector<ComputePipeline> mComputePipelineStorageList{};

	//Rendering semaphores and fences
	std::vector<VkSemaphore> mImageAvailableSemaphores{};
	std::vector<VkSemaphore> mRenderFinishedSemaphores{};
	std::vector<VkFence> mWhileRenderingFences{};

	std::vector<VkImage> mSwapChainImages{};
	std::vector<VkImageView> mSwapChainImageViews{};

	std::vector<VkCommandBuffer> mCommandBuffers{};

	std::vector<const char*> mRequiredDeviceExtension = {
		VK_KHR_SWAPCHAIN_EXTENSION_NAME,
		VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME,
		VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME,
		VK_KHR_DEPTH_STENCIL_RESOLVE_EXTENSION_NAME,
		VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME
	};

	std::vector<const char*> mValidationLayers = {};

	std::vector<VkFramebuffer> mImGUIFramebuffers;
	GUIHandler mGUIHandler;
	VkRenderPass mImGUIRenderPass;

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

	VkExtent2D mSwapChainImageExtent{};
	VkFormat mSwapChainImageFormat{};
	VkFormat mDepthFormat{};

	const uint32_t MAX_FRAMES_IN_FLIGHT = 2;
	const uint32_t PARTICLE_COUNT = 256000;

	uint32_t mCurrentFrame = 0;
	uint32_t mCurrScene = 0;

	DeltaTimeUniformObject mDtUniformObject{};

	bool mRenderingParticles = true;
	bool mFramebuffersResized = false;
	bool mSwapScenesTriggered = false;
	bool mSwitchingRenderMethod = false;
	bool mUsingDynamicRenderingForGUI = false; //For ImGui display, to not imediately switch with the one for logic while still rendering
	bool mUsingDynamicRendering = false;

	//Extra padding for x64 since x64 does not align to 16 but x86 does
	#if defined(_WIN64) || defined(__x86_64__)
		#if (defined(_DEBUG))
		uint8_t padding[14]{};
		#else
			uint8_t padding[14]{}; //Contributed by RenderGraph vector member
		#endif
	#else
		#if (defined(_DEBUG))
			uint8_t padding[2]{};
		#else
			uint8_t padding[14]{}; //Contributed by RenderGraph and UniformDescriptorManager vector member
		#endif
	#endif
};

void framebufferResizeCallback(GLFWwindow* window, int width, int height) noexcept;