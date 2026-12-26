#pragma once

#include "UniformDescriptor.hpp"
#include <iostream>

class UniformBufferDescriptor : public UniformDescriptor {
public:
	UniformBufferDescriptor(uint32_t dstBinding = 0, VkShaderStageFlagBits stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
		VkDescriptorType uniformType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, uint32_t dataSize = 0, void* dataPointer = nullptr);
	UniformBufferDescriptor(uint32_t dstBinding, VkShaderStageFlagBits stageFlags, VkDescriptorType uniformType,
		uint32_t srcDescriptorSetHandle, uint32_t srcDescriptorHandle, bool srcFromPastFrame);

	void allocateBuffers_FiF(uint32_t maxFramesInFlight);
	void setBufferInfo(VkDescriptorBufferInfo bufferInfo, uint32_t frame);
	void setSrcRef(const UniformBufferDescriptor* srcRef);
	void setDataSize(uint32_t dataSize);
	const void* getDataPointer() const;
	bool getSourceFromPastFrame() const;
	bool usesOtherBuffer() const;
	uint32_t getDataSize() const;
	VkDescriptorBufferInfo getBufferInfo(uint32_t frame) const;
	const std::vector<VkDescriptorBufferInfo>& getAllBuffersInfos_FiF() const;

	uint32_t getSrcDescriptorHandle() const;
	uint32_t getSrcDescriptorSetHandle() const;

	VkDescriptorSetLayoutBinding getDescriptorSetLayoutBinding() const override {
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
	//TODO: If each buffer for each frame in flight is allocated the same way, there is no need for a vector here
	std::vector<VkDescriptorBufferInfo> mBufferInfos_FiF;
	void* mDataPointer = nullptr;

	//For buffer descriptors that reuse existing buffers (compute writes and graphics reads same buffer)
	const UniformBufferDescriptor* mpSrcRef;
	uint32_t mSrcDescriptorHandle;
	uint32_t mSrcDescriptorSetHandle;

	uint32_t mBufferSize;

	bool mSourceFromPastFrame = false;
	bool mUsesSrcRef = false;

	//Explicit padding for compiler warning, since there is 3 bytes of padding EXCEPT when this class' size is not 
	// divisable by 8 in x86
	#if (defined(_M_IX86) || defined(__i386__))
		uint8_t padding[7] = {};
	#else
		uint8_t padding[2] = {};
	#endif
};