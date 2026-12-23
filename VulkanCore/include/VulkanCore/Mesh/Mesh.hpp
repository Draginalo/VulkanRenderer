#pragma once

#include <glm/glm.hpp>
#include <vector>
#include <vulkan/vulkan.h>
#include <array>
#include <iostream>

#include "VulkanCore/Helpers/VertexInputData.hpp"
#include "Drawable.hpp"

class Mesh : public Drawable {
public:
	~Mesh() {}

	bool createVertexBuffer(VkDevice logicalDevice, VkPhysicalDevice physicalDevice, VkCommandPool commandPool, 
		VkQueue submitQueue, const void* vertexData, VkDeviceSize vertexBufferSize, VertexInputData vertexInputData);

	bool createIndeciesBuffer(VkDevice logicalDevice, VkPhysicalDevice physicalDevice, VkCommandPool commandPool,
		VkQueue submitQueue, std::vector<uint32_t>& indecies);

	void cleanupBuffers(VkDevice logicalDevice);

	void draw(VkCommandBuffer commandBuffer, uint32_t currFrame) const override;
	std::vector<VkDescriptorBufferInfo> getBufferInfos_FiF() const override;

	const VertexInputData getVertexInputData() const;
protected:
	VertexInputData mVertexInputData{};

	VkBuffer mVertexBuffer = VK_NULL_HANDLE;
	VkBuffer mIndeciesBuffer = VK_NULL_HANDLE;
	VkDeviceMemory mVertexBufferMemory = VK_NULL_HANDLE;
	VkDeviceMemory mIndeciesBufferMemory = VK_NULL_HANDLE;

	VkDeviceSize mVertexBuffSize = 0;
	VkDeviceSize mVertexBuffOffset = 0;

	uint32_t mNumIndecies = 0;

	//Explicit padding for x86 since struct size is not divisable by 8 in x86
	//Extra padding for x64 since x64 does not align to 16 but x86 does
	#if defined(_WIN64) || defined(__x86_64__)
		#if (defined(_DEBUG))
		uint8_t padding[4]{};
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