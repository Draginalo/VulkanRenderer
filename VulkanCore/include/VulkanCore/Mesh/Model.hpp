#pragma once

#include <glm/glm.hpp>
#include <vector>
#include <vulkan/vulkan.h>
#include <array>
#include <iostream>

#include "VulkanCore/Helpers/VertexInputData.hpp"
#include "Drawable.hpp"

struct MeshData
{
	uint32_t firstVertex;
	uint32_t firstIndex;
	uint32_t numVertices;
	uint32_t numIndecies;
	uint32_t materialIndex;
};

struct ModelData
{
	std::vector<MeshData> subMeshes;
	std::vector<Vertex3D> vertices;
	std::vector<uint32_t> indecies;
};

//For drawing loaded (immutable) mesh data
class Model : public Drawable {
public:
	~Model() {}

	void assignModelData(ModelData& modelData);
	void assignVertexBuffer(VkBuffer vertexBuff, VkDeviceMemory vertexBuffMem, VertexInputData vertexInputData);
	void assignIndeciesBuffer(VkBuffer indeciesBuff, VkDeviceMemory indeciesBuffMem, uint32_t numIndecies);

	void cleanupBuffers(VkDevice logicalDevice);

	void draw(VkCommandBuffer commandBuffer, uint32_t currFrame) const override;
	std::vector<VkDescriptorBufferInfo> getBufferInfos_FiF() const override;

	const VertexInputData* getVertexInputData() const;
protected:
	ModelData mModelData;
	VertexInputData mVertexInputData{};

	VkBuffer mVertexBuffer = VK_NULL_HANDLE;
	VkBuffer mIndeciesBuffer = VK_NULL_HANDLE;
	VkDeviceMemory mVertexBufferMemory = VK_NULL_HANDLE;
	VkDeviceMemory mIndeciesBufferMemory = VK_NULL_HANDLE;

	VkDeviceSize mVertexBuffSize = 0;
	VkDeviceSize mVertexBuffOffset = 0;

	uint32_t mNumIndecies = 0;

	//Explicit padding for x86 since struct size is not divisable by 8 in x86
	//Extra padding for x64 since x64 does not align to 16 but x86 does
	#if defined(_WIN64) || defined(__x86_64__)
		#if (defined(_DEBUG))
		uint8_t padding[4]{};
		#else
			uint8_t padding[6]{}; //Contributed by RenderGraph vector member
		#endif
	#else
		#if (defined(_DEBUG))
			uint8_t padding[10]{};
		#else
			uint8_t padding[14]{}; //Contributed by RenderGraph and UniformDescriptorManager vector member
		#endif
	#endif
};