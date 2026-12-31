#pragma once 

#include "MaterialBase.hpp"

class MaterialInstance : MaterialBase
{
public:
	void bind(VkCommandBuffer commandBuffer) const override;
private:
};