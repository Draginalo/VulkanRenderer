#include "VulkanCore/Mesh/Mesh.hpp"
#include "VulkanCore/Helpers/BufferHelpers.hpp"
#include "VulkanCore/Helpers/ModelHelpers.hpp"

void Mesh::assignVertexBuffer(VkBuffer vertexBuff, VkDeviceMemory vertexBuffMem, VertexInputData vertexInputData)
{
	mVertexInputData = vertexInputData;
	mVertexBuffer = vertexBuff;
	mVertexBufferMemory = vertexBuffMem;
}

void Mesh::assignIndeciesBuffer(VkBuffer indeciesBuff, VkDeviceMemory indeciesBuffMem, uint32_t numIndecies)
{
	mNumIndecies = numIndecies;
	mIndeciesBuffer = indeciesBuff;
	mIndeciesBufferMemory = indeciesBuffMem;
}

void Mesh::cleanupBuffers(VkDevice logicalDevice)
{
	vkDestroyBuffer(logicalDevice, mVertexBuffer, nullptr);
	vkFreeMemory(logicalDevice, mVertexBufferMemory, nullptr);

	vkDestroyBuffer(logicalDevice, mIndeciesBuffer, nullptr);
	vkFreeMemory(logicalDevice, mIndeciesBufferMemory, nullptr);
}

//Noting that PVP could also be used for drawing (using descriptor sets to link vertex and index 
// buffers to GPU shader stage like uniform buffers)
void Mesh::draw(VkCommandBuffer commandBuffer, uint32_t currFrame) const
{
	(void)currFrame;

	VkDeviceSize offsets[] = { 0 };

	vkCmdBindVertexBuffers(commandBuffer, 0, 1, &mVertexBuffer, offsets);
	vkCmdBindIndexBuffer(commandBuffer, mIndeciesBuffer, 0, VK_INDEX_TYPE_UINT32);

	vkCmdDrawIndexed(commandBuffer, mNumIndecies, 1, 0, 0, 0);
}

std::vector<VkDescriptorBufferInfo> Mesh::getBufferInfos_FiF() const
{
	return { { mVertexBuffer, mVertexBuffSize, mVertexBuffOffset } };
}

const VertexInputData* Mesh::getVertexInputData() const { return &mVertexInputData; }
