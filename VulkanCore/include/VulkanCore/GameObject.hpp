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
	GameObject(const Material* pMaterial, const Model* pMeshToRender);

	const Material* getMaterial() const;
	const Model* getModel() const;

private:
	//UniformDescriptorManager mUniformDescriptorManager;

	const Material* mpMaterial = nullptr;
	const Model* mpMeshToRender = nullptr;

	Transform mTranform;

	//Explicit padding for compiler warning
	uint8_t padding[4] = {0,0,0,0};
};