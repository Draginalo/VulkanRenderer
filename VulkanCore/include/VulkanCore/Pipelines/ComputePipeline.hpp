#pragma once

#include <vulkan/vulkan.h>
#include "Pipeline.hpp"
#include "VulkanCore/Mesh/Drawable.hpp"

#include <iostream>
#include <fstream>
#include <vector>
#include <glm/glm.hpp>

class ComputePipeline : public Pipeline {
public:
	ComputePipeline();

	bool createPipeline(VkDevice logicalDevice, VkShaderModule computeShaderModule, 
		std::vector<const DescriptorSetData*> descriptorSets, glm::uvec3 groupCount);
	void bindPipeline(VkCommandBuffer commandBuffer) const override;
	bool recordPipelineCommands(VkCommandBuffer commandBuffer, const Drawable* drawable, VkImage& swapChainImage, 
		VkImageView& swapChainImageView, uint32_t imageIndex, uint32_t currFrame, void (__stdcall *fpCmdBeginRenderingKHR)(VkCommandBuffer, const VkRenderingInfo*),
		void (__stdcall *fpCmdEndRenderingKHR)(VkCommandBuffer)) const override;
private:
	glm::uvec3 mGroupCount = { 0.0, 0.0, 0.0 };

	uint8_t padding[4] = {};
};