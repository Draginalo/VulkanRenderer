#pragma once

#include <vulkan/vulkan.h>
#include "Pipeline.hpp"
#include "VulkanCore/Mesh/Mesh.hpp"

#include <iostream>
#include <fstream>
#include <vector>

//Struct to pass the main configurable values when creating the pipeline (rather than moving all the create info 
// structs as parameters). Might need to refactor to have a better way of creating different pipelines
struct ConfigurablePipelineValues {
	VkImageView targetDepthImageView;
	VkImage targetDepthImage;
	VkImageView targetMSAA_ImageView;
	VkImage targetMSAA_Image;

	VkPrimitiveTopology primitiveTopology;
	VkBool32 depthWriteEnabled;
	VkSampleCountFlagBits samples;

	uint8_t padding[4];
};

class GraphicsPipeline : public Pipeline {
public:
	GraphicsPipeline() = default;
	GraphicsPipeline(const GraphicsPipeline&) = default;
	~GraphicsPipeline() = default;
	GraphicsPipeline& operator=(const GraphicsPipeline& other) = default;

	bool createPipeline(VkDevice logicalDevice, VkExtent2D viewportExtent, VkFormat colorAttachmentFormat, 
		VkFormat depthAttachmentFormat, ConfigurablePipelineValues configValues,
		const char* vertShaderFilepath, const char* fragShaderFilepath, VertexInputData vertexInputData, 
		std::vector<VkImageView> swapChainImageViews, bool usingDynamicRendering);
	bool createRenderPass(VkDevice logicalDevice, VkFormat colorAttachmentFormat, VkFormat depthAttachmentFormat,
		VkSampleCountFlagBits samples);
	bool createPipelineFramebuffers(VkDevice logicalDevice, const std::vector<VkImageView> swapChainImageViews,
		VkImageView* attachments, uint32_t attachmentCount, uint32_t swapChainAttachmentIndex);

	void cleanupPipeline(VkDevice logicalDevice) override;
	void cleanupRenderPass(VkDevice logicalDevice);
	void cleanupFrambuffers(VkDevice logicalDevice);

	VkRenderPassBeginInfo getRenderPassBeginInfo(uint32_t framebufferIndex, VkExtent2D renderPassExtent, 
		std::array<VkClearValue, 2> clearValues);

	VkRenderPass getRenderPass() const;
	bool noLoadedFramebuffers() const;

	bool dynamicRenderingEnabled() const;

	void bindPipeline(VkCommandBuffer commandBuffer) override;
	bool recordPipelineCommands(VkCommandBuffer commandBuffer, const Drawable* drawable, VkImage& swapChainImage, 
		VkImageView& swapChainImageView, uint32_t imageIndex, uint32_t currFrame,
		void (__stdcall *fpCmdBeginRenderingKHR)(VkCommandBuffer, const VkRenderingInfo*), 
		void (__stdcall *fpCmdEndRenderingKHR)(VkCommandBuffer)) override;

	void updateRenderExtents(VkExtent2D newExtents);

	//TODO: Refactor this to have a generic vector of attachments instead of hardcoded specifics
	void updateAttachments(VkImageView targetDepthImageView, VkImage targetDepthImage, VkImageView targetMSAA_ImageView,
		VkImage targetMSAA_Image);

private:
	VkRenderPass mRenderPass = VK_NULL_HANDLE;

	VkImageView mDepthImageView = VK_NULL_HANDLE;
	VkImage mDepthImage = VK_NULL_HANDLE;

	VkImageView mMSAA_ImageView = VK_NULL_HANDLE;
	VkImage mMSAA_Image = VK_NULL_HANDLE;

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