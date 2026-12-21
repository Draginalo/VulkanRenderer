#include "VulkanCore/UniformDescriptorHandlers/UniformDescriptors/UniformBufferDescriptor.hpp"

UniformBufferDescriptor::UniformBufferDescriptor(uint32_t dstBinding, 
	VkShaderStageFlagBits stageFlags, VkDescriptorType uniformType, uint32_t framesInFlight, bool allocateBuffer, uint32_t dataSize, 
	void* dataPointer, bool sourceFromPastFrame) : UniformDescriptor(dstBinding, stageFlags, uniformType), mDataPointer(dataPointer),
	mAllocateBuffer(allocateBuffer), mSourceFromPastFrame(sourceFromPastFrame)
{ 
	mBufferInfos_FiF.assign(framesInFlight, { VK_NULL_HANDLE, 0, dataSize });
}

//Inline one liners
void UniformBufferDescriptor::setBufferInfo(VkDescriptorBufferInfo bufferInfo, uint32_t frame) { mBufferInfos_FiF[frame] = bufferInfo; }
const void* UniformBufferDescriptor::getDataPointer() const { return mDataPointer; }
void UniformBufferDescriptor::setSourceFromPastFrame(bool sourceFromPastFrame)
{ mSourceFromPastFrame = sourceFromPastFrame; }
bool UniformBufferDescriptor::getSourceFromPastFrame() const { return mSourceFromPastFrame; }
bool UniformBufferDescriptor::getAllocateBuffer() const { return mAllocateBuffer; }
VkDeviceSize UniformBufferDescriptor::getDataSize() const { return mBufferInfos_FiF[0].range; }
VkDeviceSize UniformBufferDescriptor::getBufferOffset(uint32_t frame) const { return mBufferInfos_FiF[frame].offset; }
VkDescriptorBufferInfo UniformBufferDescriptor::getBufferInfo(uint32_t frame) const { return mBufferInfos_FiF[frame]; }
const std::vector<VkDescriptorBufferInfo>& UniformBufferDescriptor::getAllBuffersInfos_FiF() const { return mBufferInfos_FiF; }