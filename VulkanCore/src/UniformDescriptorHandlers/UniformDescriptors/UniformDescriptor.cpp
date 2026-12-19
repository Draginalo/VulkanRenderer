#include "VulkanCore/UniformDescriptorHandlers/UniformDescriptors/UniformDescriptor.hpp"
#include <cassert>

UniformDescriptor::UniformDescriptor(uint32_t dstBinding, VkShaderStageFlagBits stageFlags, 
	VkDescriptorType uniformType) : mDstBinding(dstBinding), mStageFlags(stageFlags), mUniformType(uniformType), mDescriptorLevel(GLOBAL) {}

//Inline one liners
void UniformDescriptor::setDstBinding(uint32_t binding) { mDstBinding = binding; }
uint32_t UniformDescriptor::getDstBinding() const { return mDstBinding; }
void UniformDescriptor::setStageFlags(VkShaderStageFlagBits stageFlags) { mStageFlags = stageFlags; }
void UniformDescriptor::setUniformType(VkDescriptorType uniformType) { mUniformType = uniformType; }
VkDescriptorType UniformDescriptor::getUniformType() const { return mUniformType; }

VkPipelineStageFlagBits2 UniformDescriptor::shaderStageToPipelineStage() const
{
	if (mStageFlags == VK_SHADER_STAGE_VERTEX_BIT) { return VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT; }
	else if (mStageFlags == VK_SHADER_STAGE_FRAGMENT_BIT) { return VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT; }
	else if (mStageFlags == VK_SHADER_STAGE_COMPUTE_BIT) { return VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT; }
	else { assert(0); }

	return VK_PIPELINE_STAGE_2_NONE;
}

bool UniformDescriptor::operator==(const UniformDescriptor& other)
{ return other.mDstBinding == mDstBinding && other.mStageFlags == mStageFlags && other.mUniformType == mUniformType; }
