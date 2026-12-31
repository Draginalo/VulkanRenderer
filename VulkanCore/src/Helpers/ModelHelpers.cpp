#include "VulkanCore/Helpers/ModelHelpers.hpp"

#include <unordered_map>

#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>

bool loadModel(const char* modelPath, const char* materialBasePath, ModelData& modelData)
{
	tinyobj::attrib_t attrib;

	std::vector<tinyobj::shape_t> shapes;
	std::vector<tinyobj::material_t> materials;
	std::string warning;
	std::string error;

	if (!tinyobj::LoadObj(&attrib, &shapes, &materials, &warning, &error, modelPath, materialBasePath))
	{
		std::cout << "\nFailed to load obj file: " << modelPath << std::endl << "With errors: " << error << std::endl;
		return false;
	}

	std::unordered_map<Vertex3D, uint32_t> uniqueVertices{};

	modelData.subMeshes.resize(shapes.size());

	for (uint32_t i = 0; i < (uint32_t)shapes.size(); i++)
	{
		if (shapes[i].mesh.material_ids[0] == -1) { assert("ERROR LOADING MODEL MATERIALS"); }

		modelData.subMeshes[i].firstIndex = (uint32_t)modelData.indecies.size();
		modelData.subMeshes[i].firstVertex = (uint32_t)modelData.vertices.size();
		modelData.subMeshes[i].numIndecies = 0;
		modelData.subMeshes[i].numVertices = 0;
		modelData.subMeshes[i].materialIndex = static_cast<uint32_t>(shapes[i].mesh.material_ids[0]);

		for (const tinyobj::index_t& index : shapes[i].mesh.indices)
		{
			Vertex3D vertex{};
			vertex.position = {
				attrib.vertices[static_cast<uint32_t>(3 * index.vertex_index)],
				attrib.vertices[static_cast<uint32_t>(3 * index.vertex_index + 1)],
				attrib.vertices[static_cast<uint32_t>(3 * index.vertex_index + 2)]
			};

			vertex.texCoords = {
				attrib.texcoords[static_cast<uint32_t>(2 * index.texcoord_index)],
				1.0f - attrib.texcoords[static_cast<uint32_t>(2 * index.texcoord_index + 1)]
			};

			vertex.color = { 1.0f, 1.0f, 1.0f };

			//Does not add duplicate verticies (records index of that first recorded vertex instead)
			if (uniqueVertices.count(vertex) == 0)
			{
				uniqueVertices[vertex] = static_cast<uint32_t>(modelData.vertices.size());
				modelData.vertices.push_back(vertex);
				modelData.subMeshes[i].numVertices++;
			}

			modelData.indecies.push_back(uniqueVertices[vertex]);
			modelData.subMeshes[i].numIndecies++;
		}
	}

	return true;
}
