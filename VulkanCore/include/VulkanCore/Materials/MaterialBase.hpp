#pragma once 

#include "VulkanCore/Pipelines/Pipeline.hpp"

class MaterialBase
{
public:
	virtual void bind(VkCommandBuffer commandBuffer) const = 0;
	virtual ~MaterialBase() = default;
private:
};