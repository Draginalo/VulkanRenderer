#include "VulkanCore/UniformDescriptorHandlers/DescriptorSetData.hpp"

uint32_t DescriptorSetData::addDescriptor(UniformBufferDescriptor& descriptor)
{
	//Ignores allocating memory for buffer taking data from previous frames (because that data will already be allocated)
	if (!descriptor.getSourceFromPastFrame())
	{
		if (descriptor.getDescriptorSetLayoutBinding().descriptorType != VK_DESCRIPTOR_TYPE_STORAGE_BUFFER)
		{
			mTotalUniformBufferSize += descriptor.getDataSize();
		}
		else
		{
			mTotalStorageBufferSize += descriptor.getDataSize();
		}
	}

	mUniformBufferDescriptors.push_back(std::move(descriptor));
	return (uint32_t)mUniformBufferDescriptors.size() - 1;
}

uint32_t DescriptorSetData::addDescriptor(UniformImageDescriptor& descriptor)
{
	mUniformImageDescriptors.push_back(std::move(descriptor));
	return (uint32_t)mUniformImageDescriptors.size() - 1;
}

bool DescriptorSetData::createDescriptorSetLayout(VkDevice logicalDevice)
{
	std::vector<VkDescriptorSetLayoutBinding> layoutBindings = getLayoutBindings();

	VkDescriptorSetLayoutCreateInfo layoutInfo{};
	layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
	layoutInfo.bindingCount = static_cast<uint32_t>(layoutBindings.size());
	layoutInfo.pBindings = layoutBindings.data();

	if (vkCreateDescriptorSetLayout(logicalDevice, &layoutInfo, nullptr, &mDescriptorSetLayout) != VK_SUCCESS) {
		throw std::runtime_error("Failed to create descriptor set layout!");
	}

	return true;
}

bool DescriptorSetData::allocateDescriptorSetData(VkDevice logicalDevice, VkDescriptorPool descriptorPool,
	BufferData* destUniformBuffers, BufferData* destStorageBuffers, uint32_t maxFramesInFlight)
{
	std::vector<VkDescriptorSetLayout> layouts(maxFramesInFlight, mDescriptorSetLayout);

	VkDescriptorSetAllocateInfo setAllocateInfo{};
	setAllocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
	setAllocateInfo.descriptorPool = descriptorPool;
	setAllocateInfo.descriptorSetCount = static_cast<uint32_t>(maxFramesInFlight);
	setAllocateInfo.pSetLayouts = layouts.data();

	mDescriptorSets.resize(maxFramesInFlight);

	if (vkAllocateDescriptorSets(logicalDevice, &setAllocateInfo, mDescriptorSets.data()) != VK_SUCCESS)
	{
		std::cout << "\nFailed to allocate descriptor sets for graphics..." << std::endl;
		return false;
	}


	uint32_t destUniformAllocSize = destUniformBuffers->currentlyAllocatedSize;
	uint32_t destStorageAllocSize = destStorageBuffers->currentlyAllocatedSize;

	for (uint32_t i = 0; (i < maxFramesInFlight) == true; i++)
	{
		//Resets allocations for each frame (cuz each frame uses a different buffer)
		destUniformBuffers->currentlyAllocatedSize = destUniformAllocSize;
		destStorageBuffers->currentlyAllocatedSize = destStorageAllocSize;

		setDescriptorSetBuffers(destUniformBuffers, destStorageBuffers, i, maxFramesInFlight);
	}

	return true;
}

void DescriptorSetData::updateDescriptorSet(VkDevice logicalDevice, uint32_t maxFramesInFlight)
{
	for (uint32_t i = 0; (i < maxFramesInFlight) == true; i++)
	{
		size_t numPipelineUniformBuffers = mUniformBufferDescriptors.size();
		size_t numUniformImages = mUniformImageDescriptors.size();
		std::vector<VkWriteDescriptorSet> writes(numPipelineUniformBuffers + numUniformImages);
		uint32_t index = 0;

		for (size_t buff = 0; (buff < numPipelineUniformBuffers) == true; buff++)
		{
			writes[index] = mUniformBufferDescriptors[buff].getWriteDescriptorSet(mDescriptorSets[i], i);
			index++;
		}

		for (size_t img = 0; (img < numUniformImages) == true; img++)
		{
			writes[index] = mUniformImageDescriptors[img].getWriteDescriptorSet(mDescriptorSets[i], i);
			index++;
		}

		vkUpdateDescriptorSets(logicalDevice, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
	}
}

std::vector<VkDescriptorSetLayoutBinding> DescriptorSetData::getLayoutBindings()
{
	size_t numPipelineUniformBuffers = mUniformBufferDescriptors.size();
	size_t numUniformImages = mUniformImageDescriptors.size();
	uint32_t index = 0;

	std::vector<VkDescriptorSetLayoutBinding> layoutBindings(numPipelineUniformBuffers + numUniformImages);

	for (size_t i = 0;  (i < numPipelineUniformBuffers) == true; i++)
	{
		layoutBindings[index] = mUniformBufferDescriptors[i].getDescriptorSetLayoutBinding();
		index++;
	}

	for (size_t i = 0;  (i < numUniformImages) == true; i++)
	{
		layoutBindings[index] = mUniformImageDescriptors[i].getDescriptorSetLayoutBinding();
		index++;
	}

	return layoutBindings;
}

void DescriptorSetData::setDescriptorSetBuffers(BufferData* destUniformBuffers, BufferData* destStorageBuffers, uint32_t currFrame, 
uint32_t maxFramesInFlight)
{
	size_t numPipelineUniformBuffers = mUniformBufferDescriptors.size();
	for (size_t i = 0;  (i < numPipelineUniformBuffers) == true; i++)
	{
		mUniformBufferDescriptors[i].allocateBuffers_FiF(maxFramesInFlight);

		if (destUniformBuffers != nullptr && destStorageBuffers != nullptr)
		{
			VkDescriptorBufferInfo bufferInfo{};
			bufferInfo.range = mUniformBufferDescriptors[i].getDataSize();

			BufferData* bufferData = mUniformBufferDescriptors[i].getDescriptorSetLayoutBinding().descriptorType ==
				VK_DESCRIPTOR_TYPE_STORAGE_BUFFER ? destStorageBuffers : destUniformBuffers;

			uint32_t framesInFlight = (uint32_t)destStorageBuffers->buffers.size();
			uint32_t sourceFrame = (framesInFlight + currFrame - 1) % framesInFlight;

			//TODO: Add a better way to have a specific offset set for non allocated buffers
			// Avoids setting an offet since non allocated buffers should have their own buffer data defined
			// for the existing buffer it points to (the issue is that the UniformDescriptorManager handles allocating
			// buffers. potential fix is pointing to a UniformBufferDescriptor instance or ID)
			if (mUniformBufferDescriptors[i].usesOtherBuffer())
			{
				if (!mUniformBufferDescriptors[i].getSourceFromPastFrame())
				{
					sourceFrame = currFrame;
				}

				bufferInfo.offset = mUniformBufferDescriptors[i].getBufferInfo(sourceFrame).offset;
				bufferInfo.buffer = bufferData->buffers[sourceFrame];
			}
			else 
			{
				sourceFrame = currFrame;
				bufferInfo.offset = bufferData->currentlyAllocatedSize;
				bufferData->currentlyAllocatedSize += static_cast<uint32_t>(bufferInfo.range);
				bufferInfo.buffer = bufferData->buffers[sourceFrame];
			}

			mUniformBufferDescriptors[i].setBufferInfo(bufferInfo, currFrame);
		}
	}
}

void DescriptorSetData::updateBufferUniforms(void* destBuffer, uint32_t frame) const
{
	size_t numObjects = mUniformBufferDescriptors.size();

	for (size_t i = 0; (i < numObjects) == true; i++)
	{
		if (mUniformBufferDescriptors[i].getUniformType() != VK_DESCRIPTOR_TYPE_STORAGE_BUFFER)
		{
			//Converts pointer to start of destbuffer to a byte array and then offsets it to the proper data segment in the buffer
			uint8_t* bufferDataPointerOffset = static_cast<uint8_t*>(destBuffer) +
				static_cast<size_t>(mUniformBufferDescriptors[i].getBufferInfo(frame).offset);

			memcpy(bufferDataPointerOffset, mUniformBufferDescriptors[i].getDataPointer(), 
				static_cast<size_t>(mUniformBufferDescriptors[i].getDataSize()));
		}
	}
}

//Inline one liners
const std::vector<UniformBufferDescriptor>& DescriptorSetData::getUniformBufferDescriptors() const 
{ return mUniformBufferDescriptors; }
const std::vector<UniformImageDescriptor>& DescriptorSetData::getUniformImageDescriptors() const 
{ return mUniformImageDescriptors; }
VkDeviceSize DescriptorSetData::getTotalUniformBufferSize() const { return mTotalUniformBufferSize; }
VkDeviceSize DescriptorSetData::getTotalStorageBufferSize() const { return mTotalStorageBufferSize; }
const VkDescriptorSet* DescriptorSetData::getDescriptorSet(uint32_t currFrame) const { return &mDescriptorSets[currFrame]; }
VkDescriptorSetLayout DescriptorSetData::getDescriptorSetLayout() const { return mDescriptorSetLayout; }

void DescriptorSetData::setUniformBufferInfo(uint32_t bufferIndex, VkDescriptorBufferInfo bufferInfo, uint32_t frame)
{
	mUniformBufferDescriptors[bufferIndex].setBufferInfo(bufferInfo, frame);
}

void DescriptorSetData::setUniformBufferBinding(uint32_t bufferIndex, uint32_t newBinding)
{
	mUniformBufferDescriptors[bufferIndex].setDstBinding(newBinding);
}

void DescriptorSetData::setUniformBufferSrcRef(uint32_t bufferIndex, const UniformBufferDescriptor* srcRef)
{
	mUniformBufferDescriptors[bufferIndex].setSrcRef(srcRef);
}

void DescriptorSetData::cleanup(VkDevice logicalDevice) const { vkDestroyDescriptorSetLayout(logicalDevice, mDescriptorSetLayout, nullptr); }