#pragma once

#include <glm/glm.hpp>

#include "Pipelines/GraphicsPipeline.hpp"
#include "UniformDescriptorHandlers/UniformDescriptorManager.hpp"

struct Transform {
	glm::vec3 position = { 0.0, 0.0, 0.0 };
	glm::vec3 rotation = { 0.0, 0.0, 0.0 };
	glm::vec3 scale = {1.0, 1.0, 1.0};
};

//Needs a pointer to a pipeline to render with
// a uniform buffer for transform data
// a mesh pointer for the mesh to draw
class GameObject {
public:
	GameObject();
	GameObject(const Material* pMaterial, const Mesh* pMeshToRender);

	const Material* getMaterial() const;
	const Mesh* getMesh() const;

private:
	//UniformDescriptorManager mUniformDescriptorManager;

	const Material* mpMaterial = nullptr;
	const Mesh* mpMeshToRender = nullptr;

	Transform mTranform;

	//Explicit padding for compiler warning
	uint8_t padding[4] = {0,0,0,0};
};