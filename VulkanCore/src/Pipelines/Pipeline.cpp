#include "VulkanCore/Pipelines/Pipeline.hpp"

uint32_t Pipeline::mNumPipelineInstances = 0;

Pipeline::Pipeline(bool isComputePipeline) : mPipelineID(mNumPipelineInstances++), mIsComputePipeline(isComputePipeline) {}

void Pipeline::cleanupPipeline(VkDevice logicalDevice)
{
	vkDestroyPipeline(logicalDevice, mPipeline, nullptr);
	vkDestroyPipelineLayout(logicalDevice, mPipelineLayout, nullptr);
}

//Inline one liners
VkPipeline Pipeline::getPipeline() const { return mPipeline; }
VkPipelineLayout Pipeline::getPipelineLayout() const { return mPipelineLayout; }
const std::vector<const DescriptorSetData*>& Pipeline::getPipelineDescriptorSetsData() const { return mPipelineDescriptorSets; }
uint32_t Pipeline::getPipelineID() const { return mPipelineID; }
bool Pipeline::getIsComputePipeline() const { return mIsComputePipeline; }
void Pipeline::setDependencyInfo(PipelineDependencyInfo dependencyInfo) { mDependencyInfo = dependencyInfo; }
PipelineDependencyInfo* Pipeline::getPipelineDependencyInfo() { return &mDependencyInfo; }