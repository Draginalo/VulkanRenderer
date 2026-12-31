#pragma once

#include <vector>
#include <iostream>
#include "VulkanCore/Mesh/Model.hpp"

#include "VulkanCore/Helpers/VertexInputData.hpp"

bool loadModel(const char* modelPath, const char* materialBasePath, ModelData& modelData);