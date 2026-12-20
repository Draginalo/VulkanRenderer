#include "VulkanCore/UniformDescriptorHandlers/UniformDescriptors/UniformBufferDescriptor.hpp"

UniformBufferDescriptor::UniformBufferDescriptor(uint32_t dstBinding, 
	VkShaderStageFlagBits stageFlags, VkDescriptorType uniformType, bool allocateBuffer, uint32_t dataSize, void* dataPointer, 
	bool sourceFromPastFrame) : UniformDescriptor(dstBinding, stageFlags, uniformType),
	mBufferInfo({ VK_NULL_HANDLE, 0, dataSize }), mDataPointer(dataPointer), 
	mSourceFromPastFrame(sourceFromPastFrame), mAllocateBuffer(allocateBuffer) { }

//Inline one liners
void UniformBufferDescriptor::setBufferInfo(VkDescriptorBufferInfo bufferInfo) { mBufferInfo = bufferInfo; }
void UniformBufferDescriptor::setDataPointer(void* pData) { mDataPointer = pData; }
const void* UniformBufferDescriptor::getDataPointer() const { return mDataPointer; }
void UniformBufferDescriptor::setSourceFromPastFrame(bool sourceFromPastFrame)
{ mSourceFromPastFrame = sourceFromPastFrame; }
bool UniformBufferDescriptor::getSourceFromPastFrame() const { return mSourceFromPastFrame; }
bool UniformBufferDescriptor::getAllocateBuffer() const { return mAllocateBuffer; }
VkDeviceSize UniformBufferDescriptor::getDataSize() const { return mBufferInfo.range; }
VkDeviceSize UniformBufferDescriptor::getOffset() const { return mBufferInfo.offset; }
VkDescriptorBufferInfo UniformBufferDescriptor::getBufferInfo() const { return mBufferInfo; }