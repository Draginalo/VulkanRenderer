#include "VulkanCore/Mesh/BufferDrawer.hpp"

void BufferDrawer::draw(VkCommandBuffer commandBuffer, uint32_t currFrame) const
{
	(void)currFrame;
	//vkCmdBindVertexBuffers(commandBuffer, 0, 1, &(*mBufferDrawData.framesInFlightBuffers)[currFrame], &mBufferDrawData.offset);

	vkCmdDraw(commandBuffer, mBufferDrawData.numVertices, 1, 0, 0);
}

VkBuffer BufferDrawer::getLastFrameVertexBuffer() const
{
	return (*mBufferDrawData.framesInFlightBuffers)[mBufferDrawData.framesInFlightBuffers->size() - 1];
}

void BufferDrawer::setBufferDrawData(BufferDrawerData bufferData) { mBufferDrawData = bufferData; }
