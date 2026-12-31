#include "VulkanCore/VulkanManager.hpp"
#include "VulkanCore/Helpers/BufferHelpers.hpp"
#include "VulkanCore/UniformDescriptorHandlers/UniformDescriptors/UniformBufferDescriptor.hpp"
#include "VulkanCore/UniformDescriptorHandlers/UniformDescriptors/UniformImageDescriptor.hpp"
#include "VulkanCore/Helpers/TextureImageHelpers.hpp"
#include "VulkanCore/Helpers/ModelHelpers.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

bool VulkanManager::initVulkan(GLFWwindow* window, uint32_t maxFramesInFlight)
{
	std::cout << "\nInitializing Vulkan" << std::endl;

	//Window set up
	glfwSetWindowUserPointer(window, this);
	glfwSetFramebufferSizeCallback(window, framebufferResizeCallback);

	mpWindow = window;
	mMaxFramesInFlight = maxFramesInFlight;

	//Vulkan set up
	createInstance();
	setUpDebugMessenger();
	createSurface(window);
	mPhysicalDeviceManager.pickPhysicalDevice(mInstance, mSurface, mRequiredDeviceExtension);
	createLogicalDevice();
	createSwapChain(window);
	createCommandPool();
	createCommandBuffers();

	mGUIHandler.init(window, this);

	//Creates synchronization objects and adds extension function pointers
	createSyncObjects();
	registerExtensionFunctions(mInstance);

	return true;
}

bool VulkanManager::cleanupVulkan()
{
	//Waits for rendering semaphores to finish
	vkDeviceWaitIdle(mLogicalDevice);

	size_t numSwapChainImages = mSwapChainImages.size();

	for (uint32_t i = 0; i < mMaxFramesInFlight; i++)
	{
		vkDestroySemaphore(mLogicalDevice, mImageAvailableSemaphores[i], nullptr);
		vkDestroyFence(mLogicalDevice, mWhileRenderingFences[i], nullptr);
	}

	for (size_t i = 0; i < numSwapChainImages; i++)
	{
		vkDestroySemaphore(mLogicalDevice, mRenderFinishedSemaphores[i], nullptr);
	}

	mGUIHandler.cleanupGUI();

	vkDestroyCommandPool(mLogicalDevice, mCommandPool, nullptr);

	cleanupSwapChain();

	mUniformDescriptorManager.cleanup(mLogicalDevice);

	vkDestroyDevice(mLogicalDevice, nullptr);

	if (enableValidationLayers)
	{
		DestroyDebugUtilsMessengerEXT(mInstance, mDebugMessanger, nullptr);
	}

	vkDestroySurfaceKHR(mInstance, mSurface, nullptr);
	vkDestroyInstance(mInstance, nullptr);

	std::cout << "\nDeinitializing Vulkan" << std::endl;

	return false;
}

bool VulkanManager::recordCommandBuffers(uint32_t currFrame, uint32_t imageIndex)
{
	vkResetCommandBuffer(mCommandBuffers[currFrame], 0);

	//Begins command buffer recording for rendering scene (TODO: Split up into multiple command buffers probobly,
	// depending on being a graphics or compute pipeline perhaps)
	VkCommandBufferBeginInfo beginCommandBuffInfo{};
	beginCommandBuffInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

	if (vkBeginCommandBuffer(mCommandBuffers[currFrame], &beginCommandBuffInfo) != VK_SUCCESS)
	{
		std::cout << "\nFailed to begin recording command buffer..." << std::endl;
		return false;
	}

	if (mUsingDynamicRendering)
	{
		//Transitions swap chain correct formats, accesses, and stages for rendering (as resolve attachment for msaa)
		transitionImageLayout(mCommandBuffers[currFrame], mSwapChainImages[imageIndex], VK_IMAGE_LAYOUT_UNDEFINED,
			VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_ACCESS_2_NONE, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
			VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_IMAGE_ASPECT_COLOR_BIT, 1, nullptr);
	}
	//Loops though all active pipelines that are used by the drawables in the active scene
	for (Pipeline* pipelineToRender : *mActiveRenderGraph.getOrderedActivePipelines())
	{
		//Binds next active pipeline
		pipelineToRender->bindPipeline(mCommandBuffers[currFrame]);

		//Binds pipeline specific descriptor sets
		mUniformDescriptorManager.bindPipelineSpecificDescriptorSet(mCommandBuffers[currFrame], pipelineToRender,
			currFrame);

		//Injects memory barriers for next pipeline if they exist (for example if a graphics pipeline renders the result of a 
		// compute pipeline)
		handleInjectPipelineMemoryBarriers(mCommandBuffers[currFrame], pipelineToRender);

		//Executes all drawable/executables (mesh rendering or compute dispatches) by material (or by pipeline for compute)
		for (const Drawable* currDrawable :
			mActiveRenderGraph.getRenderTree()[pipelineToRender])
		{
			pipelineToRender->recordPipelineCommands(mCommandBuffers[currFrame], currDrawable,
				mSwapChainImages[imageIndex], mSwapChainImageViews[imageIndex], imageIndex, currFrame, fpCmdBeginRenderingKHR,
				fpCmdEndRenderingKHR);
		}
	}

	if (mUpdateGUICallback != nullptr) { mUpdateGUICallback(); }

	if (mUsingDynamicRendering)
	{
		//Renders ImGui
		mGUIHandler.renderGUI_DynamicRender(mCommandBuffers[currFrame], mSwapChainImageExtent, mSwapChainImageViews[imageIndex],
			fpCmdBeginRenderingKHR, fpCmdEndRenderingKHR);

		//Transitions swap chain image to the correct formats, accesses, and stages for presenting
		transitionImageLayout(mCommandBuffers[currFrame], mSwapChainImages[imageIndex], VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
			VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_2_NONE,
			VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT,
			VK_IMAGE_ASPECT_COLOR_BIT, 1, fpCmdPipelineBarrier2);
	}
	else
	{
		mGUIHandler.renderGUI(mCommandBuffers[currFrame], imageIndex, mSwapChainImageExtent);
	}

	if (vkEndCommandBuffer(mCommandBuffers[currFrame]) != VK_SUCCESS)
	{
		std::cout << "\nFailed to end command buffer recording..." << std::endl;
		return false;
	}

	return true;
}

VulkanManager::DrawResult VulkanManager::drawFrame()
{
	VkSubmitInfo submitInfo{};

	//CPU waits until fence has been signaled by GPU (rendering done from last iteration of this frame in flight's index)
	vkWaitForFences(mLogicalDevice, 1, &mWhileRenderingFences[mCurrentFrame], VK_TRUE, UINT64_MAX);

	uint32_t imageIndex;
	VkResult result = vkAcquireNextImageKHR(mLogicalDevice, mSwapChain, UINT64_MAX, mImageAvailableSemaphores[mCurrentFrame],
		VK_NULL_HANDLE, &imageIndex);

	if (result == VK_ERROR_OUT_OF_DATE_KHR)
	{
		recreateSwapChain();
		mGUIHandler.changeGUIRenderExtent(mSwapChainImageExtent, mLogicalDevice, &mSwapChainImageViews);
		return NEED_TO_RELOAD;
	}
	else if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
	{
		std::cout << "Failed to aquire next swapchain image..." << std::endl;
		return FAILED;
	}

	//Resets fence for next frame
	vkResetFences(mLogicalDevice, 1, &mWhileRenderingFences[mCurrentFrame]);
	
	//Updates the uniform buffer data all active pipelines by copying updated data into buffers
	for (Pipeline* pipelineToRender : *mActiveRenderGraph.getOrderedActivePipelines())
	{
		mUniformDescriptorManager.updatePipelineSpecificUniformBuffer(pipelineToRender, mCurrentFrame);
	}

	//Re-records command buffers because some draw data depends on the current frame (BufferDrawer) and drawables could change
	if (!recordCommandBuffers(mCurrentFrame, imageIndex)) { return FAILED; }

	std::vector<VkSemaphore> waitSemaphores = { mImageAvailableSemaphores[mCurrentFrame] };

	VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };

	submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submitInfo.waitSemaphoreCount = static_cast<uint32_t>(waitSemaphores.size());
	submitInfo.pWaitSemaphores = waitSemaphores.data();
	submitInfo.pWaitDstStageMask = waitStages;
	submitInfo.commandBufferCount = 1;
	submitInfo.pCommandBuffers = &mCommandBuffers[mCurrentFrame];
	submitInfo.signalSemaphoreCount = 1;
	submitInfo.pSignalSemaphores = &mRenderFinishedSemaphores[imageIndex];

	if (vkQueueSubmit(mGraphicsQueue, 1, &submitInfo, mWhileRenderingFences[mCurrentFrame]) != VK_SUCCESS)
	{
		std::cout << "Failed to submit command buffer to graphics queue..." << std::endl;
	}

	VkPresentInfoKHR presentInfo{};
	presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
	presentInfo.waitSemaphoreCount = 1;
	presentInfo.pWaitSemaphores = &mRenderFinishedSemaphores[imageIndex];

	VkSwapchainKHR swapChains[] = { mSwapChain };
	presentInfo.swapchainCount = 1;
	presentInfo.pSwapchains = swapChains;
	presentInfo.pImageIndices = &imageIndex;
	presentInfo.pResults = nullptr;

	result = vkQueuePresentKHR(mPresentQueue, &presentInfo);

	if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || mFramebuffersResized)
	{
		recreateSwapChain();
		mGUIHandler.changeGUIRenderExtent(mSwapChainImageExtent, mLogicalDevice, &mSwapChainImageViews);
		mFramebuffersResized = false;
		return NEED_TO_RELOAD;
	}
	else if (result != VK_SUCCESS)
	{
		std::cout << "Failed to present swap chain image..." << std::endl;
		return FAILED;
	}

	mCurrentFrame = (mCurrentFrame + 1) % mMaxFramesInFlight;

	return SUCCESS;
}

VulkanManager::~VulkanManager()
{
	cleanupVulkan();
}

bool VulkanManager::createInstance()
{
	//Saved as non const to avoid const expression compilation warning
	bool validationLayersEnabled = enableValidationLayers;
	if (validationLayersEnabled && !hasValidationLayerSupport())
	{
		std::cout << "Validation layers requested but are not avalable..." << std::endl;
		return false;
	}

	VkApplicationInfo appInfo{};
	appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	appInfo.pApplicationName = "Vulkan Renderer";
	appInfo.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
	appInfo.pEngineName = "VKRen";
	appInfo.engineVersion = VK_MAKE_VERSION(0, 1, 0);
	appInfo.apiVersion = VK_API_VERSION_1_3;

	VkInstanceCreateInfo createInfo{};
	createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	createInfo.pApplicationInfo = &appInfo;

	std::vector<const char*> extensions = getRequiredExtensions();

	createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
	createInfo.ppEnabledExtensionNames = extensions.data();

	VkDebugUtilsMessengerCreateInfoEXT debugMessengerInfo{};
	if (enableValidationLayers)
	{
		mValidationLayers.push_back("VK_LAYER_KHRONOS_validation");
		mValidationLayers.push_back("VK_LAYER_KHRONOS_synchronization2");
		populateDebugMessangerInfo(debugMessengerInfo);
		createInfo.pNext = &debugMessengerInfo;
	}

	createInfo.enabledLayerCount = static_cast<uint32_t>(mValidationLayers.size());
	createInfo.ppEnabledLayerNames = mValidationLayers.data();

	if (vkCreateInstance(&createInfo, nullptr, &mInstance) != VK_SUCCESS)
	{
		std::cout << "ERROR: Failed to create Vulkan instance..." << std::endl;
		return false;
	}

	return true;
}

bool VulkanManager::hasValidationLayerSupport()
{
	uint32_t layerCount;
	vkEnumerateInstanceLayerProperties(&layerCount, nullptr);

	std::vector<VkLayerProperties> availableLayers(layerCount);
	vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());

	for (const char* currLayer : mValidationLayers)
	{
		bool layerFound = false;

		for (const VkLayerProperties& availableLayer : availableLayers)
		{
			if (strcmp(availableLayer.layerName, currLayer))
			{
				layerFound = true;
				break;
			}
		}

		if (!layerFound)
		{
			return false;
		}
	}

	return true;
}

std::vector<const char*> VulkanManager::getRequiredExtensions()
{
	uint32_t glfwExtensionCount = 0;
	const char** glfwExtensionNames = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

	std::vector<const char*> extensions(glfwExtensionNames, glfwExtensionNames + glfwExtensionCount);

	if (enableValidationLayers)
	{
		extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
	}

	return extensions;
}

bool VulkanManager::setUpDebugMessenger()
{
	if (!enableValidationLayers) return false;

	VkDebugUtilsMessengerCreateInfoEXT debugMessengerInfo{};
	populateDebugMessangerInfo(debugMessengerInfo);

	if (CreateDebugUtilsMessengerEXT(mInstance, &debugMessengerInfo, nullptr, &mDebugMessanger) != VK_SUCCESS)
	{
		std::cout << "Failed to set up debug messages." << std::endl;
		return false;
	}

	return true;
}

void VulkanManager::populateDebugMessangerInfo(VkDebugUtilsMessengerCreateInfoEXT& debugMessengerInfo)
{
	debugMessengerInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
	debugMessengerInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
		VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
		VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
	debugMessengerInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT
		| VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT
		| VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
	debugMessengerInfo.pfnUserCallback = debugCallback;
	debugMessengerInfo.pUserData = nullptr;
}

VkResult VulkanManager::CreateDebugUtilsMessengerEXT(VkInstance instance, const VkDebugUtilsMessengerCreateInfoEXT* pCreateInfo, const VkAllocationCallbacks* pAlloator, VkDebugUtilsMessengerEXT* pDebugMessenger)
{
	//Makes function pointer to the create debug utils messenger function
	VkResult(__stdcall * func)(VkInstance, const VkDebugUtilsMessengerCreateInfoEXT*,
		const VkAllocationCallbacks*, VkDebugUtilsMessengerEXT*) =
		reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(reinterpret_cast<VkResult(*)>(
			vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT")));

	if (func != nullptr) {
		return func(instance, pCreateInfo, pAlloator, pDebugMessenger);
	}
	else {
		std::cout << "\nFailed to find vkCreateDebugUtilsMessengerEXT..." << std::endl;
		return VK_ERROR_EXTENSION_NOT_PRESENT;
	}
}

void VulkanManager::DestroyDebugUtilsMessengerEXT(VkInstance instance, VkDebugUtilsMessengerEXT debugMessenger, const VkAllocationCallbacks* pAllocator)
{
	void(__stdcall * func)(VkInstance, VkDebugUtilsMessengerEXT,
		const VkAllocationCallbacks*) = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(reinterpret_cast<void(*)>(
			vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT")));

	if (func != nullptr) {
		func(instance, debugMessenger, pAllocator);
	}
}

void VulkanManager::registerExtensionFunctions(VkInstance instance)
{
	fpCmdBeginRenderingKHR = reinterpret_cast<PFN_vkCmdBeginRenderingKHR>(reinterpret_cast<void(*)>(
		vkGetInstanceProcAddr(instance, "vkCmdBeginRenderingKHR")));
	fpCmdEndRenderingKHR = reinterpret_cast<PFN_vkCmdEndRenderingKHR>(reinterpret_cast<void(*)>(
		vkGetInstanceProcAddr(instance, "vkCmdEndRenderingKHR")));
	fpCmdPipelineBarrier2 = reinterpret_cast<PFN_vkCmdPipelineBarrier2KHR>(reinterpret_cast<void(*)>(
		vkGetInstanceProcAddr(instance, "vkCmdPipelineBarrier2KHR")));
}

VkFormat VulkanManager::findSupportedFormat(const std::vector<VkFormat>& candidates, VkImageTiling tiling,
	VkFormatFeatureFlags features) const
{
	for (VkFormat format : candidates)
	{
		VkFormatProperties properties{};
		vkGetPhysicalDeviceFormatProperties(mPhysicalDeviceManager.getPhysicalDevice(), format, &properties);

		if (tiling == VK_IMAGE_TILING_LINEAR && (properties.linearTilingFeatures & features) == features)
		{
			return format;
		}
		else if (tiling == VK_IMAGE_TILING_OPTIMAL && (properties.optimalTilingFeatures & features) == features)
		{
			return format;
		}
	}

	throw std::runtime_error("Could not find supported format...");
}

VkFormat VulkanManager::findDepthFormat()
{
	return findSupportedFormat({ VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT },
		VK_IMAGE_TILING_OPTIMAL, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
}

bool VulkanManager::hasStencilComponent(VkFormat format)
{
	return format == VK_FORMAT_D32_SFLOAT_S8_UINT || format == VK_FORMAT_D24_UNORM_S8_UINT;
}

bool VulkanManager::createLogicalDevice()
{
	//Can replace this with the previously found queue index info when determining queue family suitability
	std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
	std::set<uint32_t> queueFamilyIndecies = mPhysicalDeviceManager.getQueueFamaliesData().getVectorOfIndecies();

	float queuePriority = 1.0;

	for (uint32_t queueIndex : queueFamilyIndecies)
	{
		VkDeviceQueueCreateInfo deviceQueueCreateInfo{};
		deviceQueueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
		deviceQueueCreateInfo.queueFamilyIndex = queueIndex;
		deviceQueueCreateInfo.queueCount = 1;
		deviceQueueCreateInfo.pQueuePriorities = &queuePriority;
		queueCreateInfos.push_back(deviceQueueCreateInfo);
	}

	VkPhysicalDeviceFeatures deviceBaseFeatures{};
	deviceBaseFeatures.logicOp = true;
	deviceBaseFeatures.samplerAnisotropy = VK_TRUE;

	VkPhysicalDeviceFeatures2 deviceAdditFeatures{};
	VkPhysicalDeviceVulkan13Features deviceVulkan13Features{};
	VkPhysicalDeviceExtendedDynamicStateFeaturesEXT deviceExtendedStateFeatures{};

	deviceExtendedStateFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT;

	deviceVulkan13Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
	deviceVulkan13Features.pNext = (VkPhysicalDeviceDynamicRenderingFeatures*)&deviceExtendedStateFeatures;
	deviceVulkan13Features.dynamicRendering = VK_TRUE;
	deviceVulkan13Features.synchronization2 = VK_TRUE;

	deviceAdditFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
	deviceAdditFeatures.pNext = (VkPhysicalDeviceVulkan13Features*)&deviceVulkan13Features;
	deviceAdditFeatures.features = deviceBaseFeatures;

	VkDeviceCreateInfo deviceCreateInfo{};
	deviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	deviceCreateInfo.queueCreateInfoCount = 1;
	deviceCreateInfo.pQueueCreateInfos = queueCreateInfos.data();
	//deviceCreateInfo.pEnabledFeatures = &deviceBaseFeatures; //This is null because we ask for additional features in pNext
	deviceCreateInfo.pNext = (VkPhysicalDeviceFeatures2*)&deviceAdditFeatures;
	deviceCreateInfo.enabledExtensionCount = static_cast<uint32_t>(mRequiredDeviceExtension.size());
	deviceCreateInfo.ppEnabledExtensionNames = mRequiredDeviceExtension.data();

	{
		deviceCreateInfo.enabledLayerCount = 0;
	}

	if (vkCreateDevice(mPhysicalDeviceManager.getPhysicalDevice(), &deviceCreateInfo, nullptr, &mLogicalDevice) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create logical device..." << std::endl;
		return false;
	}

	vkGetDeviceQueue(mLogicalDevice, static_cast<uint32_t>(
		mPhysicalDeviceManager.getQueueFamaliesData().graphicsFamalyIndex), 0, &mGraphicsQueue);
	vkGetDeviceQueue(mLogicalDevice, static_cast<uint32_t>(
		mPhysicalDeviceManager.getQueueFamaliesData().computeFamalyIndex), 0, &mComputeQueue);
	vkGetDeviceQueue(mLogicalDevice, static_cast<uint32_t>(
		mPhysicalDeviceManager.getQueueFamaliesData().presentFamalyIndex), 0, &mPresentQueue);

	return true;
}

bool VulkanManager::createSurface(GLFWwindow* window)
{
	if (glfwCreateWindowSurface(mInstance, window, nullptr, &mSurface) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create window surface..." << std::endl;
		return false;
	}

	return true;
}

//Getters
VkInstance VulkanManager::getInstance() const { return mInstance; }
VkDevice VulkanManager::getLogicalDevice() const { return mLogicalDevice; }
VkSurfaceKHR VulkanManager::getSurface() const { return mSurface; }
const UniformDescriptorManager& VulkanManager::getUniformDescriptorManager() { return mUniformDescriptorManager; }
RenderGraph& VulkanManager::getRenderGraph() { return mActiveRenderGraph; }
const PhysicalDeviceManager& VulkanManager::getPhysicalDeviceManager() const { return mPhysicalDeviceManager; }
VkPhysicalDevice VulkanManager::getPhysicalDevice() const { return mPhysicalDeviceManager.getPhysicalDevice(); }
VkFormat VulkanManager::getSwapChainImageFormat() const { return mSwapChainImageFormat; }
const VkExtent2D VulkanManager::getSwapChainExtent() const { return mSwapChainImageExtent; }
const std::vector<VkImageView>& VulkanManager::getSwapChainImageViews() const { return mSwapChainImageViews; }
VkQueue VulkanManager::getGraphicsQueue() const { return mGraphicsQueue; }
bool VulkanManager::getUsingDynamicRendering() const { return mUsingDynamicRendering; }

void VulkanManager::setUsingDynamicRendering(bool usingDynamicRendering) 
{ 
	if (usingDynamicRendering == mUsingDynamicRendering) { return; }

	mUsingDynamicRendering = usingDynamicRendering;

	mGUIHandler.reloadGUI(mpWindow, this);
}

void VulkanManager::setUniformBufferDescriptorInfo(uint32_t descriptorHandle, VkDescriptorBufferInfo bufferInfo,
	uint32_t frame)
{
	mUniformDescriptorManager.setDescriptorSetBufferInfo(descriptorHandle, bufferInfo, frame);
}

void VulkanManager::setUniformBufferDescriptorBinding(uint32_t descriptorHandle, uint32_t newBinding)
{
	mUniformDescriptorManager.updateBufferDescriptorBinding(descriptorHandle, newBinding);
}

VkSurfaceFormatKHR VulkanManager::chooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR> availableFormats)
{
	for (const VkSurfaceFormatKHR& format : availableFormats)
	{
		if (format.format == VK_FORMAT_B8G8R8A8_SRGB && format.colorSpace == VK_COLORSPACE_SRGB_NONLINEAR_KHR)
		{
			return format;
		}
	}

	return availableFormats[0];
}

VkPresentModeKHR VulkanManager::chooseSwapPresentMode(const std::vector<VkPresentModeKHR> availablePresentModes)
{
	for (const VkPresentModeKHR& presentMode : availablePresentModes)
	{
		if (presentMode == VK_PRESENT_MODE_MAILBOX_KHR)
		{
			return presentMode;
		}
	}

	return VK_PRESENT_MODE_FIFO_KHR;
}

VkExtent2D VulkanManager::chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities, GLFWwindow* window)
{
	if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max())
	{
		return capabilities.currentExtent;
	}

	int width, height;
	glfwGetFramebufferSize(window, &width, &height);

	VkExtent2D extents = {
		static_cast<uint32_t>(width),
		static_cast<uint32_t>(height)
	};

	extents.width = std::max(std::min(extents.width, capabilities.maxImageExtent.width), capabilities.minImageExtent.width);
	extents.height = std::max(std::min(extents.height, capabilities.maxImageExtent.height), capabilities.minImageExtent.height);

	return extents;
}

bool VulkanManager::createSwapChain(GLFWwindow* window)
{
	SwapChainSupportDetails swapChainSupportDetails =
		mPhysicalDeviceManager.getSwapChainDetails(mPhysicalDeviceManager.getPhysicalDevice(), mSurface);

	VkSurfaceFormatKHR swapFormat = chooseSwapSurfaceFormat(swapChainSupportDetails.formats);
	VkPresentModeKHR swapPresentMode = chooseSwapPresentMode(swapChainSupportDetails.presentModes);
	VkExtent2D swapExtents = chooseSwapExtent(swapChainSupportDetails.capabilities, window);

	uint32_t imageCount = swapChainSupportDetails.capabilities.minImageCount + 1;
	if (swapChainSupportDetails.capabilities.maxImageCount > 0
		&& imageCount > swapChainSupportDetails.capabilities.maxImageCount)
	{
		imageCount = swapChainSupportDetails.capabilities.maxImageCount;
	}

	VkSwapchainCreateInfoKHR swapChainCreateInfo{};
	swapChainCreateInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
	swapChainCreateInfo.surface = mSurface;
	swapChainCreateInfo.minImageCount = imageCount;
	swapChainCreateInfo.imageFormat = swapFormat.format;
	swapChainCreateInfo.imageColorSpace = swapFormat.colorSpace;
	swapChainCreateInfo.imageExtent = swapExtents;
	swapChainCreateInfo.imageArrayLayers = 1;
	swapChainCreateInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

	uint32_t indeciesArr[] = {
		static_cast<uint32_t>(mPhysicalDeviceManager.getQueueFamaliesData().graphicsFamalyIndex),
		static_cast<uint32_t>(mPhysicalDeviceManager.getQueueFamaliesData().presentFamalyIndex)
	};

	if (mPhysicalDeviceManager.graphicsFamIsPresentFam())
	{
		swapChainCreateInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	}
	else
	{
		swapChainCreateInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
		swapChainCreateInfo.queueFamilyIndexCount = 2;
		swapChainCreateInfo.pQueueFamilyIndices = indeciesArr;
	}

	swapChainCreateInfo.preTransform = swapChainSupportDetails.capabilities.currentTransform;
	swapChainCreateInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	swapChainCreateInfo.presentMode = swapPresentMode;
	swapChainCreateInfo.clipped = VK_TRUE;
	swapChainCreateInfo.oldSwapchain = VK_NULL_HANDLE;

	if (vkCreateSwapchainKHR(mLogicalDevice, &swapChainCreateInfo, nullptr, &mSwapChain) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create swap chain..." << std::endl;
		return false;
	}

	vkGetSwapchainImagesKHR(mLogicalDevice, mSwapChain, &imageCount, nullptr);
	mSwapChainImages.resize(imageCount);
	vkGetSwapchainImagesKHR(mLogicalDevice, mSwapChain, &imageCount, mSwapChainImages.data());

	mSwapChainImageFormat = swapFormat.format;
	mSwapChainImageExtent = swapExtents;

	return createSwapChainImageViews();
}

bool VulkanManager::recreateSwapChain()
{
	int width, height = 0;
	glfwGetFramebufferSize(mpWindow, &width, &height);

	//Stalls until window is valid/maximized
	while (width == 0 || height == 0)
	{
		glfwGetFramebufferSize(mpWindow, &width, &height);
		glfwWaitEvents();
	}

	mSwapChainImageExtent.width = static_cast<uint32_t>(width);
	mSwapChainImageExtent.height = static_cast<uint32_t>(height);

	vkDeviceWaitIdle(mLogicalDevice);

	cleanupSwapChain();

	createSwapChain(mpWindow);

	return true;
}

void VulkanManager::cleanupSwapChain()
{
	for (VkImageView imageView : mSwapChainImageViews)
	{
		vkDestroyImageView(mLogicalDevice, imageView, nullptr);
	}

	vkDestroySwapchainKHR(mLogicalDevice, mSwapChain, nullptr);
}

bool VulkanManager::createSwapChainImageViews()
{
	size_t imageCount = mSwapChainImages.size();
	mSwapChainImageViews.resize(imageCount);

	for (size_t i = 0; i < imageCount; i++)
	{
		if (!createImageView(mLogicalDevice, mSwapChainImages[i], &mSwapChainImageViews[i], mSwapChainImageFormat,
			VK_IMAGE_ASPECT_COLOR_BIT, 1))
		{
			std::cout << "\nFailed to create swap chain image view..." << std::endl;
			return false;
		}
	}

	return true;
}

bool VulkanManager::createImageResources(const VkImageCreateInfo& imageCreateInfo, VkImageAspectFlags aspectFlags, VkImage& image, 
	VkImageView& imageView, VkDeviceMemory& imageMemory)
{
	if (!createImage(mLogicalDevice, mPhysicalDeviceManager.getPhysicalDevice(), imageCreateInfo, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
		image, imageMemory))
	{
		return false;
	}

	if (!createImageView(mLogicalDevice, image, &imageView, imageCreateInfo.format, aspectFlags, 1))
	{
		return false;
	}

	return true;
}

bool VulkanManager::createTextureResources(const char* path, VkImage& textureImage, VkImageView& textureImageView, 
	VkSampler& textureSampler, VkDeviceMemory& textureImageMemory)
{
	//Loads texture for model (TODO: Combine this with model loading in a dedicated model loader to save the texture and model in a 
	// storage list somewhere lfor assigning pointers to those assets)
	uint32_t texMipLevels = 0;
	createTextureImage(textureImage, textureImageMemory, path, texMipLevels);

	if (!createImageView(mLogicalDevice, textureImage, &textureImageView, VK_FORMAT_R8G8B8A8_SRGB,
		VK_IMAGE_ASPECT_COLOR_BIT, texMipLevels) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create texture image view..." << std::endl;
		return false;
	}

	//Creates texture sampler for mesh
	if (!createTextureSampler(mLogicalDevice, mPhysicalDeviceManager.getPhysicalDevice(), &textureSampler)) { return false; }

	return true;
}

uint32_t VulkanManager::createDescriptorSet()
{
	return mUniformDescriptorManager.createDescriptorSet();
}

uint32_t VulkanManager::addDescriptor(uint32_t descriptorSetHandle, UniformBufferDescriptor& descriptor)
{
	return mUniformDescriptorManager.addDescriptor(descriptorSetHandle, descriptor);
}

uint32_t VulkanManager::addDescriptor(uint32_t descriptorSetHandle, UniformImageDescriptor& descriptor)
{
	return mUniformDescriptorManager.addDescriptor(descriptorSetHandle, descriptor);
}

bool VulkanManager::loadModelFromFile(const char* modelPath, const char* materialBasePath, Model& model)
{
	ModelData modelData;

	if (!loadModel(modelPath, materialBasePath, modelData)) { return false; }

	model.assignModelData(modelData);

	bool res = true;
	VkDeviceSize vertBuffSize = sizeof(Vertex3D) * modelData.vertices.size();
	VkDeviceSize indeciesBuffSize = sizeof(modelData.indecies[0]) * static_cast<uint32_t>(modelData.indecies.size());
	
	VkBuffer vertexBuff;
	VkDeviceMemory vertexBuffMem;

	VkBuffer indeciesBuff;
	VkDeviceMemory indeciesBuffMem;

	res = createAndFillBuffer(vertexBuff, vertexBuffMem, modelData.vertices.data(), vertBuffSize,
		VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

	if (!res) { return false; }

	res = createAndFillBuffer(indeciesBuff, indeciesBuffMem, modelData.indecies.data(), indeciesBuffSize,
		VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

	if (!res) { return false; }

	model.assignVertexBuffer(vertexBuff, vertexBuffMem, Vertex3D::getVertexInputData());
	model.assignIndeciesBuffer(indeciesBuff, indeciesBuffMem, static_cast<uint32_t>(modelData.indecies.size()));

	return res;
}

bool VulkanManager::loadShaderModule(const char* path, VkShaderModule& module)
{
	std::vector<char> shaderByteCode = {};
	if (!readShaderFile(path, shaderByteCode)) { return false; }

	VkShaderModuleCreateInfo shaderModuleCreateInfo{};
	shaderModuleCreateInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	shaderModuleCreateInfo.codeSize = shaderByteCode.size();
	shaderModuleCreateInfo.pCode = reinterpret_cast<const uint32_t*>(shaderByteCode.data());

	if (vkCreateShaderModule(mLogicalDevice, &shaderModuleCreateInfo, nullptr, &module) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create shader module..." << std::endl;
		return false;
	}

	return true;
}

bool VulkanManager::loadDescriptorSets(uint32_t framesInFlight)
{
	bool res = true;

	//Creates the descriptor pool and descriptor sets for all the pipelines to be created
	res = mUniformDescriptorManager.createDescriptorPool(mLogicalDevice, framesInFlight);

	if (!res) { return false; }

	mUniformDescriptorManager.initDescriptorSets(mLogicalDevice, mPhysicalDeviceManager.getPhysicalDevice(), framesInFlight);

	return res;
}

void VulkanManager::updateDescriptorSets(uint32_t* setsToUpdate, uint32_t numSets)
{
	mUniformDescriptorManager.updateDescriptorSets(mLogicalDevice, mMaxFramesInFlight, setsToUpdate, numSets);
}

void VulkanManager::setUpdateGUICallback(UpdateGUICallback callback) { mUpdateGUICallback = std::move(callback); }

bool VulkanManager::createCommandPool()
{

	VkCommandPoolCreateInfo poolCreateInfo{};
	poolCreateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
	poolCreateInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
	poolCreateInfo.queueFamilyIndex = static_cast<uint32_t>(
		mPhysicalDeviceManager.getQueueFamaliesData().graphicsFamalyIndex);

	if (vkCreateCommandPool(mLogicalDevice, &poolCreateInfo, nullptr, &mCommandPool) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create command pool..." << std::endl;
		return false;
	}

	return true;
}

bool VulkanManager::createCommandBuffers()
{
	mCommandBuffers.resize(mMaxFramesInFlight);

	VkCommandBufferAllocateInfo commandBuffAllocateInfo{};
	commandBuffAllocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	commandBuffAllocateInfo.commandPool = mCommandPool;
	commandBuffAllocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	commandBuffAllocateInfo.commandBufferCount = (uint32_t)mMaxFramesInFlight;

	if (vkAllocateCommandBuffers(mLogicalDevice, &commandBuffAllocateInfo, mCommandBuffers.data()) != VK_SUCCESS)
	{
		std::cout << "\nFailed to allocate graphics command buffers..." << std::endl;
		return false;
	}

	commandBuffAllocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	commandBuffAllocateInfo.commandPool = mCommandPool;
	commandBuffAllocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	commandBuffAllocateInfo.commandBufferCount = 1;

	if (vkAllocateCommandBuffers(mLogicalDevice, &commandBuffAllocateInfo, &mSingleUseCommandBuffer) != VK_SUCCESS)
	{
		std::cout << "\nFailed to allocate graphics command buffers..." << std::endl;
		return false;
	}

	return true;
}

void VulkanManager::handleInjectPipelineMemoryBarriers(VkCommandBuffer commandBuffer, Pipeline* sourcePipeline)
{
	const PipelineDependencyInfo* depInfo = sourcePipeline->getPipelineDependencyInfo();
	if (depInfo->dependsOnPipeline != nullptr)
	{
		VkDependencyInfo dependencyInfo{};
		dependencyInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
		dependencyInfo.bufferMemoryBarrierCount = static_cast<uint32_t>(depInfo->buffMemBarriers.size());
		dependencyInfo.pBufferMemoryBarriers = depInfo->buffMemBarriers.data();

		fpCmdPipelineBarrier2(commandBuffer, &dependencyInfo);
	}
}

bool VulkanManager::createSyncObjects()
{
	size_t numSwapChainImages = mSwapChainImages.size();

	mImageAvailableSemaphores.resize(mMaxFramesInFlight);
	mWhileRenderingFences.resize(mMaxFramesInFlight);

	//This is to stop unsafe reusage of semaphores: https://docs.vulkan.org/guide/latest/swapchain_semaphore_reuse.html
	mRenderFinishedSemaphores.resize(numSwapChainImages);

	VkSemaphoreCreateInfo semaphoreCreateInfo{};
	semaphoreCreateInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

	VkFenceCreateInfo fenceCreateInfo{};
	fenceCreateInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	fenceCreateInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT; //Makes it so first drawFrame does not block

	for (uint32_t i = 0; i < mMaxFramesInFlight; i++)
	{
		if (vkCreateSemaphore(mLogicalDevice, &semaphoreCreateInfo, nullptr, &mImageAvailableSemaphores[i]) != VK_SUCCESS
			|| vkCreateFence(mLogicalDevice, &fenceCreateInfo, nullptr, &mWhileRenderingFences[i]) != VK_SUCCESS)
		{
			std::cout << "\nFailed to create semaphores or fence..." << std::endl;
			return false;
		}
	}

	for (size_t i = 0; i < numSwapChainImages; i++)
	{
		if (vkCreateSemaphore(mLogicalDevice, &semaphoreCreateInfo, nullptr, &mRenderFinishedSemaphores[i]) != VK_SUCCESS)
		{
			std::cout << "\nFailed to create semaphores or fence..." << std::endl;
			return false;
		}
	}

	return true;
}

bool VulkanManager::createAndFillBuffer(VkBuffer& dstBuffer, VkDeviceMemory& dstBuffMem, const void* srcData, VkDeviceSize size, 
	VkBufferUsageFlags usage, VkMemoryPropertyFlagBits memProps)
{
	VkBuffer stagingBuffer;
	VkDeviceMemory stagingBufferMemory;

	if (!createBuffer(mLogicalDevice, mPhysicalDeviceManager.getPhysicalDevice(), size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, stagingBuffer, stagingBufferMemory))
	{
		return false;
	}

	void* data;
	vkMapMemory(mLogicalDevice, stagingBufferMemory, 0, size, 0, &data);
	memcpy(data, srcData, (size_t)size);
	vkUnmapMemory(mLogicalDevice, stagingBufferMemory);

	if (!createBuffer(mLogicalDevice, mPhysicalDeviceManager.getPhysicalDevice(), size, usage, memProps, dstBuffer, dstBuffMem))
	{
		return false;
	}

	//Copies vertex data from cpu staging buffer to gpu local memory buffer
	if (!copyBuffer(stagingBuffer, dstBuffer, size))
	{
		return false;
	}

	vkDestroyBuffer(mLogicalDevice, stagingBuffer, nullptr);
	vkFreeMemory(mLogicalDevice, stagingBufferMemory, nullptr);

	return true;
}

bool VulkanManager::copyBuffer(VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size)
{
	VkCommandBuffer commandBuffer = {};
	if (!beginSingleTimeCommandBuffer(commandBuffer))
	{
		std::cout << "\nFailed to begin command buffer for buffer copy..." << std::endl;
		return false;
	}

	VkBufferCopy copyRegion{ 0, 0 };
	copyRegion.size = size;
	vkCmdCopyBuffer(commandBuffer, srcBuffer, dstBuffer, 1, &copyRegion);

	if (!submitSingleTimeCommandBuffer())
	{
		std::cout << "\nFailed to end command buffer for buffer copy..." << std::endl;
		return false;
	}

	return true;
}

bool VulkanManager::beginSingleTimeCommandBuffer(VkCommandBuffer& cmdBufferHandle)
{
	VkCommandBufferBeginInfo cmdBufferBeginInfo{};
	cmdBufferBeginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	cmdBufferBeginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

	cmdBufferHandle = mSingleUseCommandBuffer;
	return vkBeginCommandBuffer(mSingleUseCommandBuffer, &cmdBufferBeginInfo) == VK_SUCCESS;
}

bool VulkanManager::submitSingleTimeCommandBuffer()
{
	if (vkEndCommandBuffer(mSingleUseCommandBuffer) != VK_SUCCESS)
	{
		std::cout << "\nFailed to end single time command buffer..." << std::endl;
		return false;
	}

	VkSubmitInfo submitInfo{};
	submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submitInfo.commandBufferCount = 1;
	submitInfo.pCommandBuffers = &mSingleUseCommandBuffer;

	if (vkQueueSubmit(mGraphicsQueue, 1, &submitInfo, VK_NULL_HANDLE) != VK_SUCCESS)
	{
		std::cout << "\nFailed to submit single time command buffer to queue..." << std::endl;
		return false;
	}

	vkQueueWaitIdle(mGraphicsQueue);

	return true;
}

bool VulkanManager::createTextureImage(VkImage& textureImage, VkDeviceMemory& textureImageMemory, const char* imageFilename, 
	uint32_t& mipLevels)
{
	int texWidth, texHeight, texChannels;
	stbi_uc* pixels = stbi_load(imageFilename, &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);

	//Multiplied by 4 because of the 4 data channels (RGBA)
	VkDeviceSize imageSize = static_cast<VkDeviceSize>(texWidth * texHeight * 4);

	if (!pixels)
	{
		std::cout << "\nFailed to load image file: " << imageFilename << "..." << std::endl;
		return false;
	}

	VkBuffer stageBuffer;
	VkDeviceMemory stageBufferMemory;

	if (!createBuffer(mLogicalDevice, mPhysicalDeviceManager.getPhysicalDevice(), imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, stageBuffer, stageBufferMemory))
	{
		return false;
	}

	void* data;
	vkMapMemory(mLogicalDevice, stageBufferMemory, 0, imageSize, 0, &data);
	memcpy(data, pixels, static_cast<size_t>(imageSize));
	vkUnmapMemory(mLogicalDevice, stageBufferMemory);

	stbi_image_free(pixels);

	mipLevels = static_cast<uint32_t>(std::floor(std::log2(std::max(texWidth, texHeight))) + 1);
	VkFormat imageFormat = VK_FORMAT_R8G8B8A8_SRGB;

	VkImageCreateInfo imageCreateInfo{};
	imageCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
	imageCreateInfo.imageType = VK_IMAGE_TYPE_2D;
	imageCreateInfo.extent.width = static_cast<uint32_t>(texWidth);
	imageCreateInfo.extent.height = static_cast<uint32_t>(texHeight);
	imageCreateInfo.extent.depth = 1;
	imageCreateInfo.mipLevels = mipLevels;
	imageCreateInfo.arrayLayers = 1;
	imageCreateInfo.format = imageFormat;
	imageCreateInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
	imageCreateInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	imageCreateInfo.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
	imageCreateInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	imageCreateInfo.samples = VK_SAMPLE_COUNT_1_BIT;

	if (!createImage(mLogicalDevice, mPhysicalDeviceManager.getPhysicalDevice(), imageCreateInfo, 
		VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, textureImage, textureImageMemory))
	{
		std::cout << "\nFailed to create texture image..." << std::endl;
		return false;
	}

	VkCommandBuffer commandBuffer;
	if (!beginSingleTimeCommandBuffer(commandBuffer)) { return false; }

	transitionImageLayout(commandBuffer, textureImage, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
		VK_ACCESS_2_NONE, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_2_TRANSFER_BIT,
		VK_IMAGE_ASPECT_COLOR_BIT, mipLevels);

	copyBufferToImage(stageBuffer, textureImage, static_cast<uint32_t>(texWidth), static_cast<uint32_t>(texHeight), 0, commandBuffer);

	generateMipMaps(commandBuffer, textureImage, imageFormat, texWidth, texHeight, mipLevels, mPhysicalDeviceManager.getPhysicalDevice());

	if (!submitSingleTimeCommandBuffer()) { return false; }

	vkDestroyBuffer(mLogicalDevice, stageBuffer, nullptr);
	vkFreeMemory(mLogicalDevice, stageBufferMemory, nullptr);

	return true;
}

void VulkanManager::markFramebuffersResized()
{
	mFramebuffersResized = true;
}

bool QueueFamiliesData::hasAllNecessaryFamilies() const
{
	return graphicsFamalyIndex != -1 && computeFamalyIndex != -1 && presentFamalyIndex != -1;
}

std::set<uint32_t> QueueFamiliesData::getVectorOfIndecies() const
{
	return std::set<uint32_t> {
		static_cast<uint32_t>(graphicsFamalyIndex),
			static_cast<uint32_t>(computeFamalyIndex),
			static_cast<uint32_t>(presentFamalyIndex)
	};
}

VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity, VkDebugUtilsMessageTypeFlagsEXT messageType, const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserData)
{
	(void)messageSeverity;
	(void)messageType;
	(void)pUserData;

	if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
	{
		std::cerr << "\033[33m";
	}
	else if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)
	{
		std::cerr << "\033[31m";
	}

	std::cerr << "Validation Layer: " << pCallbackData->pMessage << std::endl;
	std::cerr << "Object Handles: ";

	for (uint32_t i = 0; i < pCallbackData->objectCount; i++)
	{
		std::cerr << pCallbackData->pObjects[i].objectHandle << " ";
	}

	std::cerr << "\033[0m" << std::endl << std::endl;

	return VK_FALSE;
}

void framebufferResizeCallback(GLFWwindow* window, int width, int height) noexcept
{
	(void)width;
	(void)height;

	VulkanManager* vulkanManagerRef = reinterpret_cast<VulkanManager*>(glfwGetWindowUserPointer(window));
	vulkanManagerRef->markFramebuffersResized();
}