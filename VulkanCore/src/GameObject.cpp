#include "VulkanCore/GameObject.hpp"

GameObject::GameObject() {}

GameObject::GameObject(const Material* pMaterial, const Model* pMeshToRender) : mpMaterial(pMaterial), mpMeshToRender(pMeshToRender) {}

const Material* GameObject::getMaterial() const { return mpMaterial; }
const Model* GameObject::getModel() const { return mpMeshToRender; }