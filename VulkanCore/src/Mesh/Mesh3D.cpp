#include "VulkanCore/Mesh/Mesh3D.hpp"
#include "VulkanCore/Helpers/ModelHelpers.hpp"

bool Mesh3D::createVertexDataFromModel(VkDevice logicalDevice, VkPhysicalDevice physicalDevice, VkCommandPool commandPool,
	VkQueue submitQueue, const char* modelFilepath)
{
	std::vector<Vertex3D> vertices;
	std::vector<uint32_t> indecies;

	if (!loadModel(modelFilepath, &vertices, &indecies)) { return false; }

	VkDeviceSize size = sizeof(Vertex3D) * vertices.size();
	createVertexBuffer(logicalDevice, physicalDevice, commandPool, submitQueue, vertices.data(), size, Vertex3D::getVertexInputData());

	createIndeciesBuffer(logicalDevice, physicalDevice, commandPool, submitQueue, indecies);

	return true;
}
