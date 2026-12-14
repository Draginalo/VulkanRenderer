#pragma once

#include <vulkan/vulkan.h>
#include <set>
#include <vector>

struct QueueFamiliesData {
	int graphicsFamalyIndex = -1;
	int computeFamalyIndex = -1;
	int presentFamalyIndex = -1;
	uint32_t totalQueueFamilyCount = 0;

	bool hasAllNecessaryFamilies() const;
	std::set<uint32_t> getVectorOfIndecies() const;
};

struct SwapChainSupportDetails
{
	std::vector<VkSurfaceFormatKHR> formats;
	std::vector<VkPresentModeKHR> presentModes;
	VkSurfaceCapabilitiesKHR capabilities;

	//Explicit padding for x64 since struct size is not divisable by 8 in x64
	#if defined(_WIN64) || defined(__x86_64__)
		uint8_t padding[4];
	#endif
};

struct SelectedPhysicalDeviceData
{
	QueueFamiliesData queueFamaliesData;
	VkPhysicalDevice physicalDevice;
	VkSampleCountFlagBits msaaSamples;

	//Explicit padding for x64 since struct size is not divisable by 8 in x64
#if defined(_WIN64) || defined(__x86_64__)
	uint8_t padding[4];
#endif
};

class PhysicalDeviceManager
{
public:
	bool pickPhysicalDevice(VkInstance instance, VkSurfaceKHR surface, const std::vector<const char*>& extensions);
	bool deviceIsSuitable(VkPhysicalDevice device, VkSurfaceKHR surface, 
		const std::vector<const char*>& extensions, VkPhysicalDeviceProperties& outProperties,
		QueueFamiliesData& outQueueFamData);
	QueueFamiliesData findSuitableQueueFamilies(VkPhysicalDevice device, VkSurfaceKHR surface) const;
	bool supportsDeviceExtensions(VkPhysicalDevice device, const std::vector<const char*>& extensions);
	bool supportsDeviceFeatures(VkPhysicalDevice device);
	SwapChainSupportDetails getSwapChainDetails(VkPhysicalDevice device, VkSurfaceKHR surface) const;
	
	VkSampleCountFlagBits getMsaaSampleCount() const;
	const QueueFamiliesData& getQueueFamaliesData() const;
	VkPhysicalDevice getPhysicalDevice() const;
	bool graphicsFamIsPresentFam() const;
private:
	VkSampleCountFlagBits extractMsaaSampleCount(const VkPhysicalDeviceProperties& props) const;

	SelectedPhysicalDeviceData mSelectedPhysicalDevice;
};