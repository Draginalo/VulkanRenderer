#pragma once

#include <vector>
#include <iostream>

#include "VulkanCore/Helpers/VertexInputData.hpp"

bool loadModel(const char* filepath, std::vector<Vertex3D>* vertices, std::vector<uint32_t>* indecies);