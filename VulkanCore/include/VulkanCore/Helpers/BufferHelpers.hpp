#pragma once

#include <vulkan/vulkan.h>
#include <iostream>
#include <vector>

bool createBuffer(VkDevice logicalDevice, VkPhysicalDevice physicalDevice, VkDeviceSize size, VkBufferUsageFlags usage,
	VkMemoryPropertyFlags properties, VkBuffer& buffer, VkDeviceMemory& bufferMemory);

bool copyBuffer(VkDevice logicalDevice, VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size,
	VkCommandPool commandPool, VkQueue submitQueue);

bool createFramebuffers(VkDevice logicalDevice, const std::vector<VkImageView>& swapChainImageViews,
	std::vector<VkImageView>& attachments, uint32_t swapChainAttachmentIndex,
	VkExtent2D extent, std::vector<VkFramebuffer>& framebuffers, VkRenderPass renderPass);

bool beginSingleTimeCommandBuffer(VkDevice logicalDevice, VkCommandBuffer* pCommandBuffer, VkCommandPool commandPool);
bool endSingleTimeCommandBuffer(VkDevice logicalDevice, VkCommandBuffer commandBuffer, VkCommandPool commandPool, VkQueue submitQueue);

uint32_t findMemoryType(VkPhysicalDevice physicalDevice, uint32_t typeFilter, VkMemoryPropertyFlags properties);

bool readShaderFile(const char* filepath, std::vector<char>& buffer);