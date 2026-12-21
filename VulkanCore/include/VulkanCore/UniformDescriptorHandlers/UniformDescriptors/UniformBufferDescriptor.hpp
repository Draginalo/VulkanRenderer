#pragma once

#include "UniformDescriptor.hpp"
#include <iostream>

class UniformBufferDescriptor : public UniformDescriptor {
public:
	UniformBufferDescriptor(uint32_t dstBinding = 0, VkShaderStageFlagBits stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
		VkDescriptorType uniformType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, uint32_t framesInFlight = 0, bool allocateBuffer = true, 
		uint32_t dataSize = 0, void* dataPointer = nullptr, bool sourceFromPastFrame = false);

	void setBufferInfo(VkDescriptorBufferInfo bufferInfo, uint32_t frame);
	const void* getDataPointer() const;
	void setSourceFromPastFrame(bool sourceFromPastFrame);
	bool getSourceFromPastFrame() const;
	bool getAllocateBuffer() const;
	VkDeviceSize getDataSize() const;
	VkDeviceSize getBufferOffset(uint32_t frame) const;
	VkDescriptorBufferInfo getBufferInfo(uint32_t frame) const;
	const std::vector<VkDescriptorBufferInfo>& getAllBuffersInfos_FiF() const;

	VkDescriptorSetLayoutBinding getDescriptorSetLayoutBinding() override {
		VkDescriptorSetLayoutBinding layout{};
		layout.binding = mDstBinding;
		layout.descriptorCount = 1;
		layout.descriptorType = mUniformType;
		layout.pImmutableSamplers = nullptr;
		layout.stageFlags = mStageFlags;

		return layout;
	}

	VkWriteDescriptorSet getWriteDescriptorSet(VkDescriptorSet destSet, uint32_t frame) const override {
		VkWriteDescriptorSet descriptorWrite{};
		descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		descriptorWrite.dstSet = destSet;
		descriptorWrite.dstBinding = mDstBinding;
		descriptorWrite.dstArrayElement = 0;
		descriptorWrite.descriptorType = mUniformType;
		descriptorWrite.descriptorCount = 1;
		descriptorWrite.pBufferInfo = &mBufferInfos_FiF[frame];

		return descriptorWrite;
	}
private:
	//TODO: Evaluate if a VkDescriptorBufferInfo is needed for each frame in flight (VkWriteDescriptorSet needs a ptr 
	// and if each frame has differe
	std::vector<VkDescriptorBufferInfo> mBufferInfos_FiF;
	void* mDataPointer = nullptr;

	//For buffer descriptos that reuse existing buffers (compute writes and graphics reads same buffer)
	bool mAllocateBuffer = true;
	bool mSourceFromPastFrame = false;

	//Explicit padding for compiler warning, since there is 3 bytes of padding EXCEPT when this class' size is not 
	// divisable by 8 in x86
	#if (defined(_M_IX86) || defined(__i386__))
		uint8_t padding[2] = {};
	#else
		uint8_t padding[6] = {};
	#endif
};