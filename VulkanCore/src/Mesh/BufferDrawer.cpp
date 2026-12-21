#include "VulkanCore/Mesh/BufferDrawer.hpp"

void BufferDrawer::draw(VkCommandBuffer commandBuffer, uint32_t currFrame) const
{
	vkCmdBindVertexBuffers(commandBuffer, 0, 1, &mBufferDrawData.buffDescriptors_FiF[currFrame].buffer, 
		&mBufferDrawData.buffDescriptors_FiF[currFrame].offset);

	vkCmdDraw(commandBuffer, mBufferDrawData.numVertices, 1, 0, 0);
}

void BufferDrawer::setBufferDrawData(BufferDrawerData bufferData) { mBufferDrawData = bufferData; }
std::vector<VkDescriptorBufferInfo> BufferDrawer::getBufferInfos_FiF() const 
{
	return mBufferDrawData.buffDescriptors_FiF; 
}

const VkDescriptorBufferInfo& BufferDrawer::getBufferDescriptorInfo(uint32_t frame) const
{
	return mBufferDrawData.buffDescriptors_FiF[frame];
}
