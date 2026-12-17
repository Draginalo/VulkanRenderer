#include "VulkanCore/Pipelines/Pipeline.hpp"

uint32_t Pipeline::mNumPipelineInstances = 0;

Pipeline::Pipeline(bool isComputePipeline) : mPipelineID(mNumPipelineInstances++), mIsComputePipeline(isComputePipeline) {}

std::vector<char> Pipeline::readShaderFile(const char* filepath)
{
	std::ifstream file(filepath, std::ios::ate | std::ios::binary);
	std::vector<char> buffer = {};

	if (!file.is_open())
	{
		std::cout << "\nFailed to open file: " << filepath << std::endl;
		return {};
	}

	std::streamsize fileSize = (std::streamsize)file.tellg();
	buffer.resize(static_cast<size_t>(fileSize));

	file.seekg(0);
	file.read(buffer.data(), fileSize);

	file.close();

	return buffer;
}

VkShaderModule Pipeline::createShaderModule(VkDevice logicalDevice, const std::vector<char>& shaderByteCode)
{
	VkShaderModuleCreateInfo shaderModuleCreateInfo{};
	shaderModuleCreateInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	shaderModuleCreateInfo.codeSize = shaderByteCode.size();
	shaderModuleCreateInfo.pCode = reinterpret_cast<const uint32_t*>(shaderByteCode.data());

	VkShaderModule shaderModule;

	if (vkCreateShaderModule(logicalDevice, &shaderModuleCreateInfo, nullptr, &shaderModule) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create shader module..." << std::endl;
		return VK_NULL_HANDLE;
	}

	return shaderModule;
}

void Pipeline::setPipelineDescriptorSets(std::vector<const DescriptorSetData*> sets)
{
	mPipelineDescriptorSets = sets;
}

void Pipeline::cleanupPipeline(VkDevice logicalDevice)
{
	vkDestroyPipeline(logicalDevice, mPipeline, nullptr);
	vkDestroyPipelineLayout(logicalDevice, mPipelineLayout, nullptr);
}

//Inline one liners
VkPipeline Pipeline::getPipeline() const { return mPipeline; }
VkPipelineLayout Pipeline::getPipelineLayout() const { return mPipelineLayout; }
const std::vector<const DescriptorSetData*>& Pipeline::getPipelineDescriptorSetsData() const { return mPipelineDescriptorSets; }
const UniformBufferDescriptor* Pipeline::getPipelineBufferDescriptor(uint32_t setIndex, uint32_t bufferIndex) const
{ return &(mPipelineDescriptorSets[setIndex]->getUniformBufferDescriptors())[bufferIndex]; }
uint32_t Pipeline::getPipelineID() const { return mPipelineID; }
bool Pipeline::getIsComputePipeline() const { return mIsComputePipeline; }
void Pipeline::setDependencyInfo(PipelineDependencyInfo dependencyInfo) { mDependencyInfo = dependencyInfo; }
PipelineDependencyInfo* Pipeline::getPipelineDependencyInfo() { return &mDependencyInfo; }