#include "VulkanCore/UniformDescriptorHandlers/UniformDescriptors/UniformImageDescriptor.hpp"

UniformImageDescriptor::UniformImageDescriptor(uint32_t dstBinding,
	VkShaderStageFlagBits stageFlags, VkDescriptorType uniformType, VkDescriptorImageInfo imageInfo) :
	UniformDescriptor(dstBinding, stageFlags, uniformType), mImageInfo(imageInfo) { }

void UniformImageDescriptor::setImageInfo(VkDescriptorImageInfo imageInfo) { mImageInfo = imageInfo; }