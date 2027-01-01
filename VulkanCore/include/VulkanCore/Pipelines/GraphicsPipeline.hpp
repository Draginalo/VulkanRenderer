#pragma once

#include <vulkan/vulkan.h>
#include "Pipeline.hpp"
#include "VulkanCore/Mesh/Model.hpp"

#include <iostream>
#include <fstream>
#include <vector>


struct PipelineAttachmentData
{
	VkImage                  image;
	VkImageView              imageView;
	VkImageView              resolveImageView;
	VkAccessFlags2           srcAccessMask;
	VkAccessFlags2           dstAccessMask;
	VkPipelineStageFlags2    srcStageMask;
	VkPipelineStageFlags2    dstStageMask;
	VkImageLayout            imageLayout;
	VkResolveModeFlagBits    resolveMode;
	VkImageLayout            resolveImageLayout;
	VkAttachmentLoadOp       loadOp;
	VkAttachmentStoreOp      storeOp;
	VkClearValue             clearValue;
	VkImageLayout            oldLayout;
	VkImageLayout            newLayout;
	VkFormat                 format;
	VkImageAspectFlags       aspectMask; 
	uint32_t                 mipLevels = 1;
	VkBool32				 outputToSwapchain = false;

	uint8_t padding[4];
};

//Struct to pass the main configurable values when creating the pipeline (rather than moving all the create info 
// structs as parameters). Might need to refactor to have a better way of creating different pipelines
struct ConfigurablePipelineValues {
	std::vector<const DescriptorSetData*> descriptorSets;
	std::vector<PipelineAttachmentData> attachmentData;
	const std::vector<VkImageView>* pSwapChainImageViews;
	const VertexInputData* pVertexInputData;
	ShaderData* pShaderStages;
	VkExtent2D viewportExtent;
	uint32_t shaderStages;
	VkPrimitiveTopology primitiveTopology;
	VkSampleCountFlagBits samples;
	bool depthWriteEnabled;
	bool usingDynamicRendering;

	uint8_t padding[2];

	ConfigurablePipelineValues(const ConfigurablePipelineValues&) = delete;
	ConfigurablePipelineValues(ConfigurablePipelineValues&&) = default;
	ConfigurablePipelineValues& operator=(ConfigurablePipelineValues&& other) = delete;
	ConfigurablePipelineValues& operator=(const ConfigurablePipelineValues& other) = delete;
};

class GraphicsPipeline : public Pipeline {
public:
	GraphicsPipeline() = default;
	GraphicsPipeline(const GraphicsPipeline&) = default;
	~GraphicsPipeline() = default;
	GraphicsPipeline& operator=(const GraphicsPipeline& other) = default;

	bool createPipeline(VkDevice logicalDevice, const ConfigurablePipelineValues& configValues);
	bool createRenderPass(VkDevice logicalDevice);
	bool createPipelineFramebuffers(VkDevice logicalDevice, const std::vector<VkImageView>* swapChainImageViews);

	void cleanupPipeline(VkDevice logicalDevice) override;
	void cleanupRenderPass(VkDevice logicalDevice);
	void cleanupFrambuffers(VkDevice logicalDevice);

	VkRenderPassBeginInfo getRenderPassBeginInfo(uint32_t framebufferIndex, VkExtent2D renderPassExtent, 
		std::array<VkClearValue, 2> clearValues) const;

	VkRenderPass getRenderPass() const;
	bool noLoadedFramebuffers() const;

	bool dynamicRenderingEnabled() const;

	void bindPipeline(VkCommandBuffer commandBuffer) const override;
	bool recordPipelineCommands(VkCommandBuffer commandBuffer, const Drawable* drawable, VkImage& swapChainImage, 
		VkImageView& swapChainImageView, uint32_t imageIndex, uint32_t currFrame,
		void (__stdcall *fpCmdBeginRenderingKHR)(VkCommandBuffer, const VkRenderingInfo*), 
		void (__stdcall *fpCmdEndRenderingKHR)(VkCommandBuffer)) const override;

	void updateRenderExtents(VkExtent2D newExtents);
	void updateAttachmentImages(std::vector<VkImage> newImages, std::vector<VkImageView> newImageViews);

private:
	VkRenderPass mRenderPass = VK_NULL_HANDLE;

	std::vector<PipelineAttachmentData> mAttachments;
	std::vector<VkFramebuffer> mFramebuffers;

	VkExtent2D mRenderExtent = {};

	VkSampleCountFlagBits mMSAA_PipelineSamples = VK_SAMPLE_COUNT_1_BIT;

	bool mDynamicRenderingEnabled = true;

	//Explicit padding for compiler warning (3 bits of padding EXCEPT for x86 release mode (when size of a vector 
	// is only devisible by 4 and not divisable by 8))
	#if ((defined(_M_IX86) || defined(__i386__)) && !defined(_DEBUG))
		uint8_t padding[7] = {};
	#else
		uint8_t padding[3] = {};
	#endif
};