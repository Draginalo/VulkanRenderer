#include "VulkanCore/Pipelines/ComputePipeline.hpp"

ComputePipeline::ComputePipeline() : Pipeline(true) {}

bool ComputePipeline::creatPipeline(VkDevice logicalDevice, glm::uvec3 groupCount, glm::uvec3 groupCountDivisor)
{
	if (!mPipelineDescriptorSets.empty() && mPipelineDescriptorSets[0]->getDescriptorSetLayout() == VK_NULL_HANDLE)
	{
		throw std::runtime_error("The pipeline descriptor set data must be added and initialized prior to creating the pipeline...");
	}

	std::vector<VkDescriptorSetLayout> layouts = {};
	for (const DescriptorSetData* set : mPipelineDescriptorSets)
	{
		layouts.push_back(set->getDescriptorSetLayout());
	}

	VkPipelineLayoutCreateInfo layoutInfo{};
	layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	layoutInfo.setLayoutCount = static_cast<uint32_t>(mPipelineDescriptorSets.size());
	layoutInfo.pSetLayouts = layouts.data();

	if (vkCreatePipelineLayout(logicalDevice, &layoutInfo, nullptr, &mPipelineLayout) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create compute pipeline layout..." << std::endl;
		return false;
	}

	//TODO: Allow for passing of compute shaders to assign to pipeline like graphics pipelines
	auto computeShaderCode = readShaderFile("Assets/Shaders/ByteEncoded/ComputeParticles_CS.spv");

	VkShaderModule computeShaderModule = createShaderModule(logicalDevice, computeShaderCode);

	VkPipelineShaderStageCreateInfo computeShaderStageInfo{};
	computeShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	computeShaderStageInfo.stage = VK_SHADER_STAGE_COMPUTE_BIT;
	computeShaderStageInfo.module = computeShaderModule;
	computeShaderStageInfo.pName = "main";

	VkComputePipelineCreateInfo pipelineInfo{};
	pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
	pipelineInfo.layout = mPipelineLayout;
	pipelineInfo.stage = computeShaderStageInfo;

	if (vkCreateComputePipelines(logicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &mPipeline) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create compute pipeline..." << std::endl;
		return false;
	}

	vkDestroyShaderModule(logicalDevice, computeShaderModule, nullptr);

	mGroupCount = groupCount;
	mGroupCountDivisor = groupCountDivisor;

	return true;
}

void ComputePipeline::bindPipeline(VkCommandBuffer commandBuffer)
{
	vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, mPipeline);
}

bool ComputePipeline::recordPipelineCommands(VkCommandBuffer commandBuffer, const Drawable* drawable, VkImage& swapChainImage,
	VkImageView& swapChainImageView, uint32_t imageIndex, uint32_t currFrame, void(__stdcall* fpCmdBeginRenderingKHR)(VkCommandBuffer, const VkRenderingInfo*),
	void(__stdcall* fpCmdEndRenderingKHR)(VkCommandBuffer))
{
	(void)drawable;
	(void)swapChainImage;
	(void)swapChainImageView;
	(void)currFrame;
	(void)imageIndex;
	(void)fpCmdBeginRenderingKHR;
	(void)fpCmdEndRenderingKHR;

	vkCmdDispatch(commandBuffer, 
		mGroupCount.x / mGroupCountDivisor.x, 
		mGroupCount.y / mGroupCountDivisor.y, 
		mGroupCount.z / mGroupCountDivisor.z);

	return true;
}
