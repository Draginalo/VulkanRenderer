#include "VulkanCore/UniformDescriptorHandlers/UniformDescriptorManager.hpp"
#include "VulkanCore/Helpers/BufferHelpers.hpp"

uint32_t UniformDescriptorManager::createDescriptorSet()
{	
	mGlobalDescriptorSets.push_back({});
	return (uint32_t)mGlobalDescriptorSets.size() - 1;
}

uint32_t UniformDescriptorManager::addDescriptor(uint32_t descriptorSetHandle, UniformBufferDescriptor& descriptor)
{
	//Copies necessary data from source descriptor if uses source descriptor (only really needs data size)
	if (descriptor.usesOtherBuffer())
	{
		uint32_t srcDesHandle = descriptor.getSrcDescriptorHandle();
		uint32_t srcDesSetHandle = descriptor.getSrcDescriptorSetHandle();

		descriptor.setDataSize(mGlobalDescriptorSets[srcDesSetHandle].getUniformBufferDescriptors()[srcDesHandle].getDataSize());
	}

	return mGlobalDescriptorSets[descriptorSetHandle].addDescriptor(descriptor);
}

uint32_t UniformDescriptorManager::addDescriptor(uint32_t descriptorSetHandle, UniformImageDescriptor& descriptor)
{
	return mGlobalDescriptorSets[descriptorSetHandle].addDescriptor(descriptor);
}

void UniformDescriptorManager::initDescriptorSets(VkDevice logicalDevice, VkPhysicalDevice physicalDevice, 
	uint32_t maxFramesInFlight)
{
	size_t numSets = mGlobalDescriptorSets.size();
	VkDeviceSize totalUniformBuffersSize = 0;
	VkDeviceSize totalStorageBuffersSize = 0;

	for (size_t i = 0; i < numSets; i++)
	{
		mGlobalDescriptorSets[i].createDescriptorSetLayout(logicalDevice);

		totalUniformBuffersSize += mGlobalDescriptorSets[i].getTotalUniformBufferSize();
		totalStorageBuffersSize += mGlobalDescriptorSets[i].getTotalStorageBufferSize();
	}

	createUniformBuffers(logicalDevice, physicalDevice, totalUniformBuffersSize, maxFramesInFlight);
	createSSBOs(logicalDevice, physicalDevice, totalStorageBuffersSize, maxFramesInFlight);

	BufferData uniformBufferData{};
	BufferData storageBufferData{};

	uniformBufferData.buffers = mPipelineUniformBuffers;
	storageBufferData.buffers = mPipelineDescriptorSSBOs;

	for (size_t i = 0; i < numSets; i++)
	{
		const std::vector<UniformBufferDescriptor>& buffDescriptors = mGlobalDescriptorSets[i].getUniformBufferDescriptors();
		for (uint32_t j = 0; j < (uint32_t)buffDescriptors.size(); j++)
		{
			//Copies necessary data from source descriptor if uses source descriptor (only really needs data size)
			if (buffDescriptors[j].usesOtherBuffer())
			{
				uint32_t srcDesHandle = buffDescriptors[j].getSrcDescriptorHandle();
				uint32_t srcDesSetHandle = buffDescriptors[j].getSrcDescriptorSetHandle();

				mGlobalDescriptorSets[i].setUniformBufferSrcRef(j, 
					&mGlobalDescriptorSets[srcDesSetHandle].getUniformBufferDescriptors()[srcDesHandle]);
			}
		}

		mGlobalDescriptorSets[i].allocateDescriptorSetData(logicalDevice, mDescriptorPool, &uniformBufferData, &storageBufferData, 
			maxFramesInFlight);

		mGlobalDescriptorSets[i].updateDescriptorSet(logicalDevice, maxFramesInFlight);
	}
}

bool UniformDescriptorManager::createDescriptorPool(VkDevice logicalDevice, uint32_t maxFramesInFlight)
{
	std::vector<VkDescriptorPoolSize> poolSizes{};

	std::unordered_map<VkDescriptorType, uint32_t> bufferTypeCountTracker;

	uint32_t maxSets = 0;

	for (const DescriptorSetData& set : mGlobalDescriptorSets)
	{
		//Accounts for each descriptor set per per pipeline
		maxSets++;

		for (const UniformBufferDescriptor& buffDescriptor : set.getUniformBufferDescriptors())
		{
			if (bufferTypeCountTracker.find(buffDescriptor.getUniformType()) == bufferTypeCountTracker.end())
			{
				bufferTypeCountTracker[buffDescriptor.getUniformType()] = 1;
			}
			else {
				bufferTypeCountTracker[buffDescriptor.getUniformType()]++;
			}
		}

		for (const UniformImageDescriptor& imageDescriptor : set.getUniformImageDescriptors())
		{
			if (bufferTypeCountTracker.find(imageDescriptor.getUniformType()) == bufferTypeCountTracker.end())
			{
				bufferTypeCountTracker[imageDescriptor.getUniformType()] = 1;
			}
			else {
				bufferTypeCountTracker[imageDescriptor.getUniformType()]++;
			}
		}
	}

	for (std::pair<VkDescriptorType, uint32_t> descriptorCount : bufferTypeCountTracker)
	{
		poolSizes.push_back({ descriptorCount.first, descriptorCount.second * maxFramesInFlight });
	}

	VkDescriptorPoolCreateInfo poolInfo{};
	poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
	poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
	poolInfo.pPoolSizes = poolSizes.data();
	poolInfo.maxSets = maxSets * maxFramesInFlight; 

	if (vkCreateDescriptorPool(logicalDevice, &poolInfo, nullptr, &mDescriptorPool) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create descriptor pool..." << std::endl;
		return false;
	}

	return true;
}

bool UniformDescriptorManager::createUniformBuffers(VkDevice logicalDevice, VkPhysicalDevice physicalDevice, VkDeviceSize bufferSize, 
	uint32_t maxFramesInFlight)
{
	mPipelineUniformBuffers.resize(maxFramesInFlight);
	mPipelineUniformBuffersMemory.resize(maxFramesInFlight);
	mPipelineUniformBuffersMapped.resize(maxFramesInFlight);

	for (uint32_t i = 0; i < maxFramesInFlight; i++)
	{
		createBuffer(logicalDevice, physicalDevice, bufferSize, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, mPipelineUniformBuffers[i],
			mPipelineUniformBuffersMemory[i]);

		if (vkMapMemory(logicalDevice, mPipelineUniformBuffersMemory[i], 0, bufferSize, 0, &mPipelineUniformBuffersMapped[i]) != VK_SUCCESS)
		{
			std::cout << "\nFailed to map memory for uniform buffer..." << std::endl;
			return false;
		}
	}

	return true;
}

bool UniformDescriptorManager::createSSBOs(VkDevice logicalDevice, VkPhysicalDevice physicalDevice, VkDeviceSize bufferSize, 
	uint32_t maxFramesInFlight)
{
	mPipelineDescriptorSSBOs.resize(maxFramesInFlight);
	mPipelineDescriptorSSBOsMemory.resize(maxFramesInFlight);

	for (uint32_t i = 0; i < maxFramesInFlight; i++)
	{
		//TODO: Add a way to set the flags like: VK_BUFFER_USAGE_VERTEX_BUFFER_BIT
		if (!createBuffer(logicalDevice, physicalDevice, bufferSize, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | 
			VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, 
			mPipelineDescriptorSSBOs[i], mPipelineDescriptorSSBOsMemory[i]))
			{ return false; }
	}

	return true;
}

void UniformDescriptorManager::updatePipelineSpecificUniformBuffer(Pipeline* pipeline, uint32_t currFrame)
{
	for (const DescriptorSetData* set : pipeline->getPipelineDescriptorSetsData())
	{
		set->updateBufferUniforms(mPipelineUniformBuffersMapped[currFrame], currFrame);
	}
}

//TODO: Refactor to allow for more efficient binding and updating of uniforms (based on frequency)
void UniformDescriptorManager::bindPipelineSpecificDescriptorSet(VkCommandBuffer commandBuffer, Pipeline* pipeline, 
	uint32_t currFrame)
{
	VkPipelineBindPoint bindPoint = pipeline->getIsComputePipeline() ? 
		VK_PIPELINE_BIND_POINT_COMPUTE : VK_PIPELINE_BIND_POINT_GRAPHICS;

	for (const DescriptorSetData* set : pipeline->getPipelineDescriptorSetsData())
	{
		vkCmdBindDescriptorSets(commandBuffer, bindPoint, pipeline->getPipelineLayout(), 0, 1,
			set->getDescriptorSet(currFrame), 0, nullptr);
	}
}

void UniformDescriptorManager::bindSSBOs(VkCommandBuffer commandBuffer, uint32_t currFrame, uint32_t numParticles)
{
	VkDeviceSize offsets[] = { 0 };
	vkCmdBindVertexBuffers(commandBuffer, 0, 1, &mPipelineDescriptorSSBOs[currFrame], offsets);

	vkCmdDraw(commandBuffer, numParticles, 1, 0, 0);
}

bool UniformDescriptorManager::addDataToSSBOs(VkDevice logicalDevice, void* pData, uint32_t setHandle, uint32_t descriptorHandle,
	uint32_t frame) const
{
	const UniformBufferDescriptor& pDescriptorData = mGlobalDescriptorSets[setHandle].getUniformBufferDescriptors()[descriptorHandle];
	if (pDescriptorData.getSourceFromPastFrame()) { 
		std::cout << "\nCan't add data to previous frame data" << std::endl;
		return false; 
	}

	size_t numBuffers = mPipelineDescriptorSSBOsMemory.size();

	for (size_t i = 0; i < numBuffers; i++)
	{
		void* bufferDataPointer;
		vkMapMemory(logicalDevice, mPipelineDescriptorSSBOsMemory[i], pDescriptorData.getBufferInfo(frame).offset, 
			pDescriptorData.getDataSize(), 0, &bufferDataPointer);
		memcpy(bufferDataPointer, pData, (size_t)pDescriptorData.getDataSize());
		vkUnmapMemory(logicalDevice, mPipelineDescriptorSSBOsMemory[i]);
	}

	return true;
}

void UniformDescriptorManager::cleanup(VkDevice logicalDevice)
{
	size_t numBuffers = mPipelineUniformBuffers.size();

	for (uint32_t i = 0; i < numBuffers; i++)
	{
		vkDestroyBuffer(logicalDevice, mPipelineUniformBuffers[i], nullptr);
		vkFreeMemory(logicalDevice, mPipelineUniformBuffersMemory[i], nullptr);
	}

	numBuffers = mPipelineDescriptorSSBOs.size();

	for (uint32_t i = 0; i < numBuffers; i++)
	{
		vkDestroyBuffer(logicalDevice, mPipelineDescriptorSSBOs[i], nullptr);
		vkFreeMemory(logicalDevice, mPipelineDescriptorSSBOsMemory[i], nullptr);
	}

	for (DescriptorSetData set : mGlobalDescriptorSets)
	{
		set.cleanup(logicalDevice);
	}

	vkDestroyDescriptorPool(logicalDevice, mDescriptorPool, nullptr);
}

const std::vector<VkBuffer>& UniformDescriptorManager::getPipelineDescriptorSSBO() const { return mPipelineDescriptorSSBOs; }
const DescriptorSetData* UniformDescriptorManager::getDescriptorSet(uint32_t setHandle) const { return &mGlobalDescriptorSets[setHandle]; }

void UniformDescriptorManager::setDescriptorSetBufferInfo(uint32_t setHandle, uint32_t descriptorHandle, VkDescriptorBufferInfo bufferInfo, 
	uint32_t frame)
{
	mGlobalDescriptorSets[setHandle].setUniformBufferInfo(descriptorHandle, bufferInfo, frame);
}

void UniformDescriptorManager::updateBufferDescriptorBinding(uint32_t setHandle, uint32_t descriptorHandle, uint32_t newBinding)
{
	mGlobalDescriptorSets[setHandle].setUniformBufferBinding(descriptorHandle, newBinding);
}

void UniformDescriptorManager::updateDescriptorSets(VkDevice logicalDevice, uint32_t maxFramesInFlight, 
	uint32_t* setsToUpdate, uint32_t numSets)
{
	for (uint32_t i = 0; i < numSets; i++)
	{
		mGlobalDescriptorSets[setsToUpdate[i]].updateDescriptorSet(logicalDevice, maxFramesInFlight);
	}
}