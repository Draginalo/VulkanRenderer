#pragma once 

#include "MaterialBase.hpp"

class MaterialC : public MaterialBase
{
public:
	void bind(VkCommandBuffer commandBuffer) const override;
private:
};