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
	std::vector<RenderNode> sceneGameObjects = {};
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

	VulkanManager() = default;
	~VulkanManager();

	bool initVulkan(GLFWwindow* window, uint32_t maxFramesInFlight);
	bool recordCommandBuffers(uint32_t currFrame, uint32_t imageIndex);
	DrawResult drawFrame();


	////RESOURCE CREATORS////

	bool createImageResources(const VkImageCreateInfo& imageCreateInfo, VkImageAspectFlags aspectFlags, VkImage& image, 
		VkImageView& imageView, VkDeviceMemory& imageMemory);
	bool createTextureResources(const char* path, VkImage& textureImage, VkImageView& textureImageView, VkSampler& textureSampler,
		VkDeviceMemory& textureImageMemory);
	bool loadModelFromFile(const char* modelPath, const char* materialBasePath, Model& model);
	bool loadShaderModule(const char* path, VkShaderModule& module);


	////MISC////

	VkFormat findDepthFormat();
	void setUpdateGUICallback(UpdateGUICallback callback);
	void setUsingDynamicRendering(bool usingDynamicRendering);
	void markFramebuffersResized();
	void addRenderGraphDependencyInfo(Pipeline* targetPipeline, const PipelineDependencyInfo& depInfo);


	////GETTERS////

	VkInstance getInstance() const;
	VkDevice getLogicalDevice() const;
	VkSurfaceKHR getSurface() const;
	RenderGraph& getRenderGraph(); //TODO: Look into adding a better way to avoid this non const return
	const PhysicalDeviceManager& getPhysicalDeviceManager() const;
	VkPhysicalDevice getPhysicalDevice() const;
	VkFormat getSwapChainImageFormat() const;
	const VkExtent2D getSwapChainExtent() const;
	const std::vector<VkImageView>& VulkanManager::getSwapChainImageViews() const;
	VkQueue getGraphicsQueue() const;
	bool getUsingDynamicRendering() const;


	////DESCRIPTOR SET HANDLING////

	const UniformDescriptorManager& getUniformDescriptorManager(); //TODO: Perhaps add more proxy functions to not need this a lot

	//Returns handle to created descriptor set
	uint32_t createDescriptorSet();

	//Returns handle to created descriptor (conatins set handle and descriptor type)
	uint32_t addDescriptor(uint32_t descriptorSetHandle, UniformBufferDescriptor& descriptor);
	uint32_t addDescriptor(uint32_t descriptorSetHandle, UniformImageDescriptor& descriptor);

	bool loadDescriptorSets(uint32_t framesInFlight);
	void updateDescriptorSets(uint32_t* setsToUpdate, uint32_t numSets);

	//For the purposes of changing what buffer data is used at runtime (for cases such as swapping buffers)
	// Don't forget to call updateDescriptorSets after all changes to descriptor sets have been made
	void setUniformBufferDescriptorInfo(uint32_t descriptorHandle, VkDescriptorBufferInfo bufferInfo,
		uint32_t frame);

	//For the purposes of changing descriptor bindings at runtime (eg. for swapping buffers without needing to change buffer info)
	// Don't forget to call updateDescriptorSets after all changes to descriptor sets have been made
	void setUniformBufferDescriptorBinding(uint32_t descriptorHandle, uint32_t newBinding);

	//Function pointers for additional feature functions
	static void(__stdcall* fpCmdBeginRenderingKHR)(VkCommandBuffer, const VkRenderingInfo*);
	static void(__stdcall* fpCmdEndRenderingKHR)(VkCommandBuffer);
	static void(__stdcall* fpCmdPipelineBarrier2)(VkCommandBuffer, const VkDependencyInfo*);
private:
	bool createInstance();
	bool cleanupVulkan();
	bool createSurface(GLFWwindow* window);
	bool createLogicalDevice();

	////EXTENDION HELPERS////
	std::vector<const char*> getRequiredExtensions();
	void registerExtensionFunctions(VkInstance instance);

	////DEBUGGING////
	bool hasValidationLayerSupport();
	bool setUpDebugMessenger();
	void populateDebugMessangerInfo(VkDebugUtilsMessengerCreateInfoEXT& debugMessengerInfo);
	VkResult CreateDebugUtilsMessengerEXT(VkInstance instance, const VkDebugUtilsMessengerCreateInfoEXT* pCreateInfo,
		const VkAllocationCallbacks* pAlloator, VkDebugUtilsMessengerEXT* pDebugMessenger);
	void DestroyDebugUtilsMessengerEXT(VkInstance instance, VkDebugUtilsMessengerEXT debugMessenger,
		const VkAllocationCallbacks* pAllocator);

	////FORMATING HELPERS////
	VkFormat findSupportedFormat(const std::vector<VkFormat>& candidates, VkImageTiling tiling, 
		VkFormatFeatureFlags features) const;
	bool hasStencilComponent(VkFormat format);

	////SWAPCHAIN////
	VkSurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR> availableFormats);
	VkPresentModeKHR chooseSwapPresentMode(const std::vector<VkPresentModeKHR> availablePresentModes);
	VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities, GLFWwindow* window);
	bool createSwapChain(GLFWwindow* window);
	bool createSwapChainImageViews();
	bool recreateSwapChain();
	void cleanupSwapChain();
	

	////COMMAND BUFFERS////
	bool createCommandPool();
	bool createCommandBuffers();
	bool beginSingleTimeCommandBuffer(VkCommandBuffer& cmdBufferHandle);
	bool submitSingleTimeCommandBuffer();

	////SYNCHRONIZATION////
	bool createSyncObjects();

	////DATA BUFFERS////
	bool createAndFillBuffer(VkBuffer& dstBuffer, VkDeviceMemory& dstBuffMem, const void* srcData, VkDeviceSize size,
		VkBufferUsageFlags usage, VkMemoryPropertyFlagBits memProps);
	bool copyBuffer(VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size);
	bool createTextureImage(VkImage& textureImage, VkDeviceMemory& textureImageMemory, const char* imageFilename, 
		uint32_t& mipLevels);

	UniformDescriptorManager mUniformDescriptorManager{};
	PhysicalDeviceManager mPhysicalDeviceManager;
	GUIHandler mGUIHandler;
	RenderGraph mActiveRenderGraph{};

	VkDebugUtilsMessengerEXT mDebugMessanger{};

	VkCommandPool mCommandPool = VK_NULL_HANDLE;
	VkCommandBuffer mSingleUseCommandBuffer{};

	VkSurfaceKHR mSurface = VK_NULL_HANDLE;
	VkSwapchainKHR mSwapChain = VK_NULL_HANDLE;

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