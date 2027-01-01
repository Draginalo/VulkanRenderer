#pragma once

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <vulkan/vulkan.h>
#include <iostream>
#include <vector>
#include <unordered_map>
#include <array>
#include <chrono>

#include "VulkanCore/Helpers/VertexInputData.hpp"
#include "DescriptorSetData.hpp"
#include "VulkanCore/Pipelines/Pipeline.hpp"

//Uniform buffer struct for mvp matrecies with explicit alignment specefied to match shader uniform alignment
// Could also use #define GLM_FORCE_DEFAULT_ALIGNED_GENTYPES but does not always catch alignment for nested structs
struct ModelViewProjectionUniformObject {
	alignas(16) glm::mat4 model;
	alignas(16) glm::mat4 view;
	alignas(16) glm::mat4 proj;
};

struct DeltaTimeUniformObject {
	float dt;
};

class UniformDescriptorManager {
public:
	bool createDescriptorPool(VkDevice logicalDevice, uint32_t maxFramesInFlight);
	uint32_t createDescriptorSet();

	uint32_t addDescriptor(uint32_t descriptorSetHandle, UniformBufferDescriptor& descriptor);
	uint32_t addDescriptor(uint32_t descriptorSetHandle, UniformImageDescriptor& descriptor);

	void initDescriptorSets(VkDevice logicalDevice,
		VkPhysicalDevice physicalDevice, uint32_t maxFramesInFlight);

	void updatePipelineSpecificUniformBuffer(const Pipeline* pipeline, uint32_t currFrame);
	void bindPipelineSpecificDescriptorSet(VkCommandBuffer commandBuffer, const Pipeline* pipeline, uint32_t currFrame);

	void bindSSBOs(VkCommandBuffer commandBuffer, uint32_t currFrame, uint32_t numParticles);
	bool addDataToSSBOs(VkDevice logicalDevice, void* pData, uint32_t descriptorHandle, uint32_t frame) const;

	void cleanup(VkDevice logicalDevice);

	const std::vector<VkBuffer>& getPipelineDescriptorSSBO() const;
	const UniformDescriptor* getDescriptor(uint32_t descriptorHandle) const;
	const DescriptorSetData* getDescriptorSet(uint32_t setHandle) const;
	void setDescriptorSetBufferInfo(uint32_t descriptorHandle, VkDescriptorBufferInfo bufferInfo, uint32_t frame);
	 
	void updateBufferDescriptorBinding(uint32_t descriptorHandle, uint32_t newBinding);
	void updateDescriptorSets(VkDevice logicalDevice, uint32_t maxFramesInFlight, uint32_t* setsToUpdate, uint32_t numSets);
private:
	bool createUniformBuffers(VkDevice logicalDevice, VkPhysicalDevice physicalDevice, VkDeviceSize bufferSize,
		uint32_t maxFramesInFlight);

	bool createSSBOs(VkDevice logicalDevice, VkPhysicalDevice physicalDevice, VkDeviceSize bufferSize, uint32_t maxFramesInFlight);

	VkDescriptorPool mDescriptorPool = VK_NULL_HANDLE;

	std::vector<DescriptorSetData> mGlobalDescriptorSets;

	//Pipeline Descriptor Set Buffers
	std::vector<VkBuffer> mPipelineUniformBuffers;
	std::vector<VkDeviceMemory> mPipelineUniformBuffersMemory;
	std::vector<void*> mPipelineUniformBuffersMapped;

	std::vector<VkBuffer> mPipelineDescriptorSSBOs;
	std::vector<VkDeviceMemory> mPipelineDescriptorSSBOsMemory;

	//Explicit padding for compiler warning (0 bits of padding EXCEPT for x86 release mode (when size of a vector 
	// is only devisible by 4 and not divisable by 8))
	#if ((defined(_M_IX86) || defined(__i386__)) && !defined(_DEBUG))
		uint8_t padding[4] = {};
	#endif
};