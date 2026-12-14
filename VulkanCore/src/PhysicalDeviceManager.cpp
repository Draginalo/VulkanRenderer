#include "VulkanCore/PhysicalDeviceManager.hpp"

#include <iostream>

bool PhysicalDeviceManager::pickPhysicalDevice(VkInstance instance, VkSurfaceKHR surface,
	const std::vector<const char*>& extensions)
{
	uint32_t deviceCount = 0;
	vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
	if (deviceCount == 0)
	{
		return false;
	}

	std::vector<VkPhysicalDevice> devices(deviceCount);
	vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());

	std::cout << "PHYSICAL DEVICES FOUND: " << std::endl;

	bool foundDevice = false;
	std::string selectedDeviceName = "";
	VkPhysicalDeviceProperties outProps = {};
	QueueFamiliesData outQueueFamData = {};
	for (VkPhysicalDevice currDevice : devices)
	{
		if (deviceIsSuitable(currDevice, surface, extensions, outProps, outQueueFamData) && !foundDevice)
		{
			foundDevice = true;
			selectedDeviceName = outProps.deviceName;
			mSelectedPhysicalDevice.physicalDevice = currDevice;
			mSelectedPhysicalDevice.msaaSamples = extractMsaaSampleCount(outProps);
			mSelectedPhysicalDevice.queueFamaliesData = outQueueFamData;
		}
	}

	if (!foundDevice) { std::cout << "\nFailed to find suitable physical device..." << std::endl << std::endl; }
	else { std::cout << "\nSelected Device: " << selectedDeviceName << std::endl << std::endl; }

	std::cout.flush();

	return foundDevice;
}

bool PhysicalDeviceManager::deviceIsSuitable(VkPhysicalDevice device, VkSurfaceKHR surface,
	const std::vector<const char*>& extensions, VkPhysicalDeviceProperties& outProperties, 
	QueueFamiliesData& outQueueFamData)
{
	vkGetPhysicalDeviceProperties(device, &outProperties);

	bool supportsExtensions = supportsDeviceExtensions(device, extensions);

	bool swapChainAdequite = false;
	if (supportsExtensions)
	{
		SwapChainSupportDetails swapChainDetails = getSwapChainDetails(device, surface);
		swapChainAdequite = !swapChainDetails.formats.empty() && !swapChainDetails.presentModes.empty();
	}


	outQueueFamData = findSuitableQueueFamilies(device, surface);
	bool isSuitable = outQueueFamData.hasAllNecessaryFamilies()
		&& outProperties.apiVersion >= VK_API_VERSION_1_3
		&& supportsExtensions
		&& swapChainAdequite
		&& supportsDeviceFeatures(device);

	//Log queue device data
	uint32_t apiVer = outProperties.apiVersion;
	std::cout << "API Version: " << VK_API_VERSION_VARIANT(apiVer) << "."
		<< VK_API_VERSION_MAJOR(apiVer) << "." << VK_API_VERSION_MINOR(apiVer) << "." << VK_API_VERSION_PATCH(apiVer)
		<< " | #Queue Families: " << outQueueFamData.totalQueueFamilyCount << " | Has All Necessary Families: "
		<< isSuitable << " | IsSuitable: " << isSuitable << " | " << outProperties.deviceName << std::endl;

	return isSuitable;
}

QueueFamiliesData PhysicalDeviceManager::findSuitableQueueFamilies(VkPhysicalDevice device, VkSurfaceKHR surface) const
{
	QueueFamiliesData queueIndexInfo{};

	uint32_t queuePropertiesCount = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(device, &queuePropertiesCount, nullptr);

	queueIndexInfo.totalQueueFamilyCount = queuePropertiesCount;
	std::vector<VkQueueFamilyProperties> queueProperties(queuePropertiesCount);
	vkGetPhysicalDeviceQueueFamilyProperties(device, &queuePropertiesCount, queueProperties.data());

	uint32_t i = 0;
	//Checks for graphics support
	for (const VkQueueFamilyProperties& queueProperty : queueProperties)
	{
		//Not using an asyncronous compute queue
		if ((queueProperty.queueFlags & VK_QUEUE_GRAPHICS_BIT) && (queueProperty.queueFlags & VK_QUEUE_COMPUTE_BIT))
		{
			queueIndexInfo.graphicsFamalyIndex = static_cast<int>(i);
			queueIndexInfo.computeFamalyIndex = static_cast<int>(i);
		}

		VkBool32 presentSupported = VK_FALSE;
		vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupported);

		if (presentSupported)
		{
			queueIndexInfo.presentFamalyIndex = static_cast<int>(i);
		}

		if (queueIndexInfo.hasAllNecessaryFamilies())
		{
			break;
		}

		i++;
	}

	return queueIndexInfo;
}

bool PhysicalDeviceManager::supportsDeviceExtensions(VkPhysicalDevice device, const std::vector<const char*>& extensions)
{
	uint32_t queueExtensionsCount = 0;
	vkEnumerateDeviceExtensionProperties(device, nullptr, &queueExtensionsCount, nullptr);

	std::vector<VkExtensionProperties> avalableQueueExtensions(queueExtensionsCount);
	vkEnumerateDeviceExtensionProperties(device, nullptr, &queueExtensionsCount, avalableQueueExtensions.data());

	std::set<std::string> requiredExtensionNames(extensions.begin(), extensions.end());

	//Checks for extension support by removing extension from required extensions list when one is found
	for (const VkExtensionProperties& queueExtension : avalableQueueExtensions)
	{
		requiredExtensionNames.erase(queueExtension.extensionName);
	}

	return requiredExtensionNames.empty();
}

bool PhysicalDeviceManager::supportsDeviceFeatures(VkPhysicalDevice device)
{
	//Checks for feature support
	VkPhysicalDeviceFeatures2 deviceFeatures{};
	VkPhysicalDeviceVulkan13Features deviceVulkan13Features{};
	VkPhysicalDeviceExtendedDynamicStateFeaturesEXT deviceExtendedStateFeatures{};

	deviceExtendedStateFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT;

	deviceVulkan13Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
	deviceVulkan13Features.pNext = (VkPhysicalDeviceDynamicRenderingFeatures*)&deviceExtendedStateFeatures;

	deviceFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
	deviceFeatures.pNext = (VkPhysicalDeviceVulkan13Features*)&deviceVulkan13Features;

	vkGetPhysicalDeviceFeatures2(device, &deviceFeatures);

	return deviceVulkan13Features.synchronization2 && deviceVulkan13Features.dynamicRendering &&
		deviceExtendedStateFeatures.extendedDynamicState && deviceFeatures.features.samplerAnisotropy
		&& deviceFeatures.features.logicOp;
}

SwapChainSupportDetails PhysicalDeviceManager::getSwapChainDetails(VkPhysicalDevice device, VkSurfaceKHR surface) const
{
	SwapChainSupportDetails swapChainDetails{};

	vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, surface, &swapChainDetails.capabilities);

	uint32_t formatsCount;
	vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatsCount, nullptr);

	if (formatsCount != 0)
	{
		swapChainDetails.formats.resize(formatsCount);
		vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatsCount, swapChainDetails.formats.data());
	}

	uint32_t presentModesCount;
	vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModesCount, nullptr);

	if (presentModesCount != 0)
	{
		swapChainDetails.presentModes.resize(presentModesCount);
		vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModesCount, swapChainDetails.presentModes.data());
	}

	return swapChainDetails;
}

VkSampleCountFlagBits PhysicalDeviceManager::getMsaaSampleCount() const
{
	return mSelectedPhysicalDevice.msaaSamples;
}

const QueueFamiliesData& PhysicalDeviceManager::getQueueFamaliesData() const
{
	return mSelectedPhysicalDevice.queueFamaliesData;
}

VkPhysicalDevice PhysicalDeviceManager::getPhysicalDevice() const
{
	return mSelectedPhysicalDevice.physicalDevice;
}

bool PhysicalDeviceManager::graphicsFamIsPresentFam() const
{
	return mSelectedPhysicalDevice.queueFamaliesData.graphicsFamalyIndex == 
		mSelectedPhysicalDevice.queueFamaliesData.presentFamalyIndex;
}

VkSampleCountFlagBits PhysicalDeviceManager::extractMsaaSampleCount(const VkPhysicalDeviceProperties& props) const
{
	VkSampleCountFlags count = props.limits.framebufferColorSampleCounts & props.limits.sampledImageDepthSampleCounts;

	if (count & VK_SAMPLE_COUNT_64_BIT) { return VK_SAMPLE_COUNT_64_BIT; }
	else if (count & VK_SAMPLE_COUNT_32_BIT) { return VK_SAMPLE_COUNT_32_BIT; }
	else if (count & VK_SAMPLE_COUNT_16_BIT) { return VK_SAMPLE_COUNT_16_BIT; }
	else if (count & VK_SAMPLE_COUNT_8_BIT) { return VK_SAMPLE_COUNT_8_BIT; }
	else if (count & VK_SAMPLE_COUNT_4_BIT) { return VK_SAMPLE_COUNT_4_BIT; }
	else if (count & VK_SAMPLE_COUNT_2_BIT) { return VK_SAMPLE_COUNT_2_BIT; }

	return VK_SAMPLE_COUNT_1_BIT;
}