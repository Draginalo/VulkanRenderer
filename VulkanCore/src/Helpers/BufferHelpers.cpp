#include "VulkanCore/Helpers/BufferHelpers.hpp"
#include <fstream>

bool createBuffer(VkDevice logicalDevice, VkPhysicalDevice physicalDevice, VkDeviceSize size,
	VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkBuffer& buffer, VkDeviceMemory& bufferMemory)
{
	VkBufferCreateInfo bufferInfo{};
	bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	bufferInfo.size = size;
	bufferInfo.usage = usage;
	bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	if (vkCreateBuffer(logicalDevice, &bufferInfo, nullptr, &buffer) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create vertex buffer..." << std::endl;
		return false;
	}

	VkMemoryRequirements memoryRequirments{};
	vkGetBufferMemoryRequirements(logicalDevice, buffer, &memoryRequirments);

	VkMemoryAllocateInfo memoryAllocateInfo{};
	memoryAllocateInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	memoryAllocateInfo.allocationSize = memoryRequirments.size;
	memoryAllocateInfo.memoryTypeIndex = findMemoryType(physicalDevice, memoryRequirments.memoryTypeBits,
		properties);

	//TODO: Do not allocate memory for each individual buffer. Refactor to allocate for many different objects with a 
	// single allocation using offset parameters (could use https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator
	// library)
	if (vkAllocateMemory(logicalDevice, &memoryAllocateInfo, nullptr, &bufferMemory) != VK_SUCCESS)
	{
		std::cout << "\nFailed to allocate memory for vertex buffer..." << std::endl;
		return false;
	}

	vkBindBufferMemory(logicalDevice, buffer, bufferMemory, 0);

	return true;
}

bool createFramebuffers_FIF(VkDevice logicalDevice, const std::vector<VkImageView>* swapChainImageViews,
	std::vector<VkImageView>& attachments, uint32_t swapChainAttachmentIndex,
	VkExtent2D extent, std::vector<VkFramebuffer>& framebuffers, VkRenderPass renderPass)
{
	if (renderPass == VK_NULL_HANDLE) { return false; }
	size_t frames = swapChainImageViews->size();

	framebuffers.resize(frames);

	for (size_t i = 0; i < frames; i++)
	{
		attachments[swapChainAttachmentIndex] = swapChainImageViews->at(i);

		VkFramebufferCreateInfo framebufferInfo{};
		framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
		framebufferInfo.renderPass = renderPass;
		framebufferInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
		framebufferInfo.pAttachments = attachments.data();
		framebufferInfo.width = extent.width;
		framebufferInfo.height = extent.height;
		framebufferInfo.layers = 1;

		if (vkCreateFramebuffer(logicalDevice, &framebufferInfo, nullptr, &framebuffers[i]) != VK_SUCCESS)
		{
			std::cout << "\nFailed to create framebuffer..." << std::endl;
			return false;
		}
	}

	return true;
}

uint32_t findMemoryType(VkPhysicalDevice physicalDevice, uint32_t typeFilter, VkMemoryPropertyFlags properties)
{
	VkPhysicalDeviceMemoryProperties memoryProperties{};
	vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memoryProperties);

	for (uint32_t i = 0; (i < memoryProperties.memoryTypeCount) == true; i++)
	{
		if ((typeFilter & (1 << i)) && (memoryProperties.memoryTypes[i].propertyFlags & properties) == properties)
		{
			return i;
		}
	}

	throw std::runtime_error("Failed to find suitable memory type...");
	//return UINT32_MAX;
}

bool readShaderFile(const char* filepath, std::vector<char>& buffer)
{
	std::ifstream file(filepath, std::ios::ate | std::ios::binary);

	if (!file.is_open())
	{
		std::cout << "\nFailed to open file: " << filepath << std::endl;
		return false;
	}

	std::streamsize fileSize = (std::streamsize)file.tellg();
	buffer.resize(static_cast<size_t>(fileSize));

	file.seekg(0);
	file.read(buffer.data(), fileSize);

	file.close();

	return true;
}