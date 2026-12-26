#include "VulkanCore/UniformDescriptorHandlers/UniformDescriptors/UniformBufferDescriptor.hpp"

UniformBufferDescriptor::UniformBufferDescriptor(uint32_t dstBinding, 
	VkShaderStageFlagBits stageFlags, VkDescriptorType uniformType, uint32_t dataSize, void* dataPointer) : 
	UniformDescriptor(dstBinding, stageFlags, uniformType), mDataPointer(dataPointer), mSrcDescriptorHandle(0), 
	mSrcDescriptorSetHandle(0), mSourceFromPastFrame(false)
{ 
	mBufferSize = dataSize;
	mUsesSrcRef = false;
}

UniformBufferDescriptor::UniformBufferDescriptor(uint32_t dstBinding, VkShaderStageFlagBits stageFlags, VkDescriptorType uniformType, 
	uint32_t srcDescriptorSetHandle, uint32_t srcDescriptorHandle, bool srcFromPastFrame) :
	UniformDescriptor(dstBinding, stageFlags, uniformType), mpSrcRef(nullptr), mSrcDescriptorHandle(srcDescriptorHandle), 
	mSrcDescriptorSetHandle(srcDescriptorSetHandle), mSourceFromPastFrame(srcFromPastFrame), mUsesSrcRef(true) {}

//Inline one liners
void UniformBufferDescriptor::allocateBuffers_FiF(uint32_t maxFramesInFlight) { mBufferInfos_FiF.resize(maxFramesInFlight); }
void UniformBufferDescriptor::setBufferInfo(VkDescriptorBufferInfo bufferInfo, uint32_t frame) 
{ 
	mBufferInfos_FiF[frame] = bufferInfo; 
}
void UniformBufferDescriptor::setSrcRef(const UniformBufferDescriptor* srcRef) { mpSrcRef = srcRef; }
void UniformBufferDescriptor::setDataSize(uint32_t dataSize) { mBufferSize = dataSize; }
uint32_t UniformBufferDescriptor::getDataSize() const { return mBufferSize; }
bool UniformBufferDescriptor::usesOtherBuffer() const
{
	return mUsesSrcRef;
}
bool UniformBufferDescriptor::getSourceFromPastFrame() const 
{ 
	return mSourceFromPastFrame; 
}
const void* UniformBufferDescriptor::getDataPointer() const
{
	return mUsesSrcRef ? mpSrcRef->getDataPointer() : mDataPointer;
}
VkDescriptorBufferInfo UniformBufferDescriptor::getBufferInfo(uint32_t frame) const 
{ 
	return mUsesSrcRef ? mpSrcRef->getBufferInfo(frame) : mBufferInfos_FiF[frame];
}
const std::vector<VkDescriptorBufferInfo>& UniformBufferDescriptor::getAllBuffersInfos_FiF() const 
{ 
	return mUsesSrcRef ? mpSrcRef->getAllBuffersInfos_FiF() : mBufferInfos_FiF;
}

uint32_t UniformBufferDescriptor::getSrcDescriptorHandle() const { return mSrcDescriptorHandle; }
uint32_t UniformBufferDescriptor::getSrcDescriptorSetHandle() const { return mSrcDescriptorSetHandle; }