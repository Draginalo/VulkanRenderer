#include "VulkanCore/GameObject.hpp"

GameObject::GameObject() {}

GameObject::GameObject(const Material* pMaterial, const Mesh* pMeshToRender) : mpMaterial(pMaterial), mpMeshToRender(pMeshToRender) {}

const Material* GameObject::getMaterial() const { return mpMaterial; }
const Mesh* GameObject::getMesh() const { return mpMeshToRender; }