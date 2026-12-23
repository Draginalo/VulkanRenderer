#include "VulkanCore/Pipelines/GraphicsPipeline.hpp"
#include "VulkanCore/UniformDescriptorHandlers/UniformDescriptorManager.hpp"
#include "VulkanCore/Helpers/TextureImageHelpers.hpp"
#include "VulkanCore/Helpers/BufferHelpers.hpp"

bool GraphicsPipeline::createPipeline(VkDevice logicalDevice, VkExtent2D viewportExtent, ConfigurablePipelineValues configValues,
	const char* vertShaderFilepath, const char* fragShaderFilepath, VertexInputData vertexInputData, 
	std::vector<VkImageView> swapChainImageViews, bool usingDynamicRendering)
{
	if (!mPipelineDescriptorSets.empty() && mPipelineDescriptorSets[0]->getDescriptorSetLayout() == VK_NULL_HANDLE)
	{
		throw std::runtime_error("The pipeline descriptor set data must be added and initialized prior to creating the pipeline...");
	}

	mDynamicRenderingEnabled = usingDynamicRendering;

	mRenderExtent = viewportExtent;
	mAttachments = configValues.attachmentData;
	mMSAA_PipelineSamples = configValues.samples;

	if (!mDynamicRenderingEnabled)
	{
		createRenderPass(logicalDevice);
		
		createPipelineFramebuffers(logicalDevice, swapChainImageViews);
	}

	std::vector<VkDescriptorSetLayout> layouts = {};
	for (const DescriptorSetData* set : mPipelineDescriptorSets)
	{
		layouts.push_back(set->getDescriptorSetLayout());
	}

	VkPipelineLayoutCreateInfo pipelineLayoutCreateInfo{};
	pipelineLayoutCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	pipelineLayoutCreateInfo.setLayoutCount = static_cast<uint32_t>(layouts.size());
	pipelineLayoutCreateInfo.pushConstantRangeCount = 0;
	pipelineLayoutCreateInfo.pPushConstantRanges = nullptr;
	pipelineLayoutCreateInfo.pSetLayouts = layouts.data();

	if (vkCreatePipelineLayout(logicalDevice, &pipelineLayoutCreateInfo, nullptr, &mPipelineLayout) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create graphics pipeline layout..." << std::endl;
		return false;
	}

	std::vector<char> vertShaderCode;
	std::vector<char> fragShaderCode;

	vertShaderCode = readShaderFile(vertShaderFilepath);
	fragShaderCode = readShaderFile(fragShaderFilepath);

	VkShaderModule vertShaderModule = createShaderModule(logicalDevice, vertShaderCode);
	VkShaderModule fragShaderModule = createShaderModule(logicalDevice, fragShaderCode);

	VkPipelineShaderStageCreateInfo vertShaderStageCreateInfo{};
	vertShaderStageCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	vertShaderStageCreateInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
	vertShaderStageCreateInfo.module = vertShaderModule;
	vertShaderStageCreateInfo.pName = "main";

	VkPipelineShaderStageCreateInfo fragShaderStageCreateInfo{};
	fragShaderStageCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	fragShaderStageCreateInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
	fragShaderStageCreateInfo.module = fragShaderModule;
	fragShaderStageCreateInfo.pName = "main";

	VkPipelineShaderStageCreateInfo shaderStages[] = { vertShaderStageCreateInfo, fragShaderStageCreateInfo };

	std::vector<VkDynamicState> dynamicStates{
		VK_DYNAMIC_STATE_VIEWPORT,
		VK_DYNAMIC_STATE_SCISSOR
	};

	VkPipelineDynamicStateCreateInfo dynamicStateCreateInfo{};
	dynamicStateCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
	dynamicStateCreateInfo.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
	dynamicStateCreateInfo.pDynamicStates = dynamicStates.data();

	VkVertexInputBindingDescription vertexBindingDescription;
	std::vector<VkVertexInputAttributeDescription> vertexAttributeDescription;

	VkPipelineInputAssemblyStateCreateInfo assemblyInputInfo{};
	assemblyInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
	assemblyInputInfo.topology = configValues.primitiveTopology;
	assemblyInputInfo.primitiveRestartEnable = VK_FALSE;

	vertexBindingDescription = vertexInputData.vertexInputBinding;
	vertexAttributeDescription = vertexInputData.vertexInputAttributes;

	VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
	vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
	vertexInputInfo.vertexBindingDescriptionCount = 1;
	vertexInputInfo.pVertexBindingDescriptions = &vertexBindingDescription;
	vertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(vertexAttributeDescription.size());
	vertexInputInfo.pVertexAttributeDescriptions = vertexAttributeDescription.data();

	VkViewport viewport{};
	viewport.x = 0;
	viewport.y = 0;
	viewport.width = (float)viewportExtent.width;
	viewport.height = (float)viewportExtent.height;
	viewport.minDepth = 0.0;
	viewport.maxDepth = 1.0;
	(void)viewport; //To be used

	VkRect2D scissorRect{};
	scissorRect.offset = { 0, 0 };
	scissorRect.extent = viewportExtent;

	VkPipelineViewportStateCreateInfo viewportCreateInfo{};
	viewportCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
	viewportCreateInfo.viewportCount = 1;
	viewportCreateInfo.scissorCount = 1;

	VkPipelineRasterizationStateCreateInfo rasterizationInfo{};
	rasterizationInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
	rasterizationInfo.depthClampEnable = VK_FALSE;
	rasterizationInfo.rasterizerDiscardEnable = VK_FALSE;
	rasterizationInfo.polygonMode = VK_POLYGON_MODE_FILL;
	rasterizationInfo.lineWidth = 1.0;
	rasterizationInfo.cullMode = VK_CULL_MODE_BACK_BIT;
	rasterizationInfo.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; //Counter clockwise due to y coord being inverted
	rasterizationInfo.depthBiasEnable = VK_FALSE;
	rasterizationInfo.depthBiasConstantFactor = 0.0;
	rasterizationInfo.depthBiasClamp = 0.0;
	rasterizationInfo.depthBiasSlopeFactor = 0.0;

	VkPipelineMultisampleStateCreateInfo multisamplingInfo{};
	multisamplingInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
	multisamplingInfo.sampleShadingEnable = VK_FALSE;
	multisamplingInfo.minSampleShading = 1.0f;
	multisamplingInfo.rasterizationSamples = configValues.samples;
	multisamplingInfo.pSampleMask = nullptr;
	multisamplingInfo.alphaToCoverageEnable = VK_FALSE;
	multisamplingInfo.alphaToOneEnable = VK_FALSE;

	VkPipelineDepthStencilStateCreateInfo depthStencilInfo{};
	depthStencilInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
	depthStencilInfo.depthTestEnable = VK_TRUE;
	depthStencilInfo.depthWriteEnable = configValues.depthWriteEnabled;
	depthStencilInfo.depthCompareOp = VK_COMPARE_OP_LESS;
	depthStencilInfo.depthBoundsTestEnable = VK_FALSE;
	depthStencilInfo.stencilTestEnable = VK_FALSE;

	VkPipelineColorBlendAttachmentState colorBlendAttachment{};
	colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT
		| VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
	colorBlendAttachment.blendEnable = VK_TRUE;
	colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
	colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
	colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
	colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;

	VkPipelineColorBlendStateCreateInfo blendStateCreateInfo{};
	blendStateCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
	blendStateCreateInfo.logicOpEnable = VK_FALSE;
	blendStateCreateInfo.logicOp = VK_LOGIC_OP_COPY;
	blendStateCreateInfo.attachmentCount = 1;
	blendStateCreateInfo.pAttachments = &colorBlendAttachment;
	blendStateCreateInfo.blendConstants[0] = 0.0f;
	blendStateCreateInfo.blendConstants[1] = 0.0f;
	blendStateCreateInfo.blendConstants[2] = 0.0f;
	blendStateCreateInfo.blendConstants[3] = 0.0f;

	std::vector<VkFormat> colorFormats = {};
	VkFormat depthFormat = {};
	for (size_t i = 0; i < mAttachments.size(); i++)
	{
		if (mAttachments[i].aspectMask & VK_IMAGE_ASPECT_DEPTH_BIT)
		{
			depthFormat = mAttachments[i].format;
		}
		else
		{
			colorFormats.push_back(mAttachments[i].format);
		}
	}

	VkPipelineRenderingCreateInfoKHR dynamicPipelineInfo{};
	dynamicPipelineInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR;
	dynamicPipelineInfo.colorAttachmentCount = static_cast<uint32_t>(colorFormats.size());
	dynamicPipelineInfo.pColorAttachmentFormats = colorFormats.data();
	dynamicPipelineInfo.depthAttachmentFormat = depthFormat;

	VkGraphicsPipelineCreateInfo graphicsPipelineCreateInfo{};
	graphicsPipelineCreateInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
	graphicsPipelineCreateInfo.stageCount = 2;
	graphicsPipelineCreateInfo.pStages = shaderStages;
	graphicsPipelineCreateInfo.pVertexInputState = &vertexInputInfo;
	graphicsPipelineCreateInfo.pInputAssemblyState = &assemblyInputInfo;
	graphicsPipelineCreateInfo.pViewportState = &viewportCreateInfo;
	graphicsPipelineCreateInfo.pRasterizationState = &rasterizationInfo;
	graphicsPipelineCreateInfo.pMultisampleState = &multisamplingInfo;
	graphicsPipelineCreateInfo.pDepthStencilState = &depthStencilInfo;
	graphicsPipelineCreateInfo.pColorBlendState = &blendStateCreateInfo;
	graphicsPipelineCreateInfo.pDynamicState = &dynamicStateCreateInfo;
	graphicsPipelineCreateInfo.layout = mPipelineLayout;
	graphicsPipelineCreateInfo.subpass = 0;
	graphicsPipelineCreateInfo.basePipelineHandle = VK_NULL_HANDLE;
	graphicsPipelineCreateInfo.basePipelineIndex = -1;

	if (!mDynamicRenderingEnabled) 
	{
		graphicsPipelineCreateInfo.renderPass = mRenderPass;
	}
	else
	{
		graphicsPipelineCreateInfo.renderPass = VK_NULL_HANDLE;
		graphicsPipelineCreateInfo.pNext = &dynamicPipelineInfo;
	}

	if (vkCreateGraphicsPipelines(logicalDevice, VK_NULL_HANDLE, 1, &graphicsPipelineCreateInfo, nullptr, 
		&mPipeline) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create graphics pipeline..." << std::endl;
		return false;
	}

	vkDestroyShaderModule(logicalDevice, vertShaderModule, nullptr);
	vkDestroyShaderModule(logicalDevice, fragShaderModule, nullptr);

	return true;
}

bool GraphicsPipeline::createRenderPass(VkDevice logicalDevice)
{
	std::vector<VkAttachmentDescription> attachmentDescriptions{};
	std::vector<VkAttachmentReference> colorAttachmentRefs{};
	VkAttachmentReference depthAttachmentRef{};
	VkAttachmentReference msaaResolveAttachmentRef{};

	VkAttachmentDescription currAttachmentDescription = {};
	VkAttachmentReference currAttachmentRef{};
	int resolveAttachmentSrcIndex = -1;

	for (size_t i = 0; i < mAttachments.size(); i++)
	{
		currAttachmentDescription.format = mAttachments[i].format;
		currAttachmentDescription.samples = mMSAA_PipelineSamples;
		currAttachmentDescription.loadOp = mAttachments[i].loadOp;
		currAttachmentDescription.storeOp = mAttachments[i].storeOp;
		currAttachmentDescription.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		currAttachmentDescription.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		currAttachmentDescription.initialLayout = mAttachments[i].oldLayout;
		currAttachmentDescription.finalLayout = mAttachments[i].newLayout;

		attachmentDescriptions.push_back(currAttachmentDescription);

		currAttachmentRef.attachment = static_cast<uint32_t>(i);
		currAttachmentRef.layout = mAttachments[i].imageLayout;

		if (mAttachments[i].aspectMask & VK_IMAGE_ASPECT_DEPTH_BIT)
		{
			depthAttachmentRef = currAttachmentRef;
		}
		else
		{
			if (mAttachments[i].outputToSwapchain)
			{
				if (mMSAA_PipelineSamples != VK_SAMPLE_COUNT_1_BIT)
				{
					resolveAttachmentSrcIndex = (int)i;
				}
			}

			colorAttachmentRefs.push_back(currAttachmentRef);
		}
	}

	if (resolveAttachmentSrcIndex != -1)
	{
		currAttachmentDescription.format = mAttachments[(size_t)resolveAttachmentSrcIndex].format;
		currAttachmentDescription.samples = VK_SAMPLE_COUNT_1_BIT;
		currAttachmentDescription.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		currAttachmentDescription.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		currAttachmentDescription.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		currAttachmentDescription.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		currAttachmentDescription.initialLayout = mAttachments[(size_t)resolveAttachmentSrcIndex].oldLayout;
		currAttachmentDescription.finalLayout = mAttachments[(size_t)resolveAttachmentSrcIndex].newLayout;

		attachmentDescriptions.push_back(currAttachmentDescription);

		msaaResolveAttachmentRef.attachment = static_cast<uint32_t>(attachmentDescriptions.size() - 1);
		msaaResolveAttachmentRef.layout = mAttachments[(size_t)resolveAttachmentSrcIndex].imageLayout;
	}

	VkSubpassDescription subPassDescription{};
	subPassDescription.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	subPassDescription.colorAttachmentCount = static_cast<uint32_t>(colorAttachmentRefs.size());
	subPassDescription.pColorAttachments = colorAttachmentRefs.data();
	subPassDescription.pDepthStencilAttachment = &depthAttachmentRef;
	subPassDescription.pResolveAttachments = resolveAttachmentSrcIndex != -1 ? &msaaResolveAttachmentRef : VK_NULL_HANDLE;

	//Dependencies to only allow image transitions to happen after the image has been retreived
	VkSubpassDependency subPassDepedency{};
	subPassDepedency.srcSubpass = VK_SUBPASS_EXTERNAL;
	subPassDepedency.dstSubpass = 0;
	subPassDepedency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
	subPassDepedency.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
	subPassDepedency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
	subPassDepedency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

	VkRenderPassCreateInfo renderPassCreateInfo{};
	renderPassCreateInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
	renderPassCreateInfo.attachmentCount = static_cast<uint32_t>(attachmentDescriptions.size());
	renderPassCreateInfo.pAttachments = attachmentDescriptions.data();
	renderPassCreateInfo.subpassCount = 1;
	renderPassCreateInfo.pSubpasses = &subPassDescription;
	renderPassCreateInfo.dependencyCount = 1;
	renderPassCreateInfo.pDependencies = &subPassDepedency;

	if (vkCreateRenderPass(logicalDevice, &renderPassCreateInfo, nullptr, &mRenderPass) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create render pass..." << std::endl;
		return false;
	}

	return true;
}

bool GraphicsPipeline::createPipelineFramebuffers(VkDevice logicalDevice, const std::vector<VkImageView>& swapChainImageViews)
{
	std::vector<VkImageView> attachmentViews = {};
	int outputIndex = -1;
	for (size_t i = 0; i < mAttachments.size(); i++)
	{
		if (mAttachments[i].outputToSwapchain) { outputIndex = (int)i; }
		attachmentViews.push_back(mAttachments[i].imageView);
	}

	//TODO: Refactor this so that there does not have to be an output to swapchain attachment
	if (outputIndex == -1 || mMSAA_PipelineSamples != VK_SAMPLE_COUNT_1_BIT)
	{
		attachmentViews.push_back(VK_NULL_HANDLE);
		outputIndex = (int)attachmentViews.size() - 1;
	}

	return createFramebuffers(logicalDevice, swapChainImageViews, attachmentViews, (uint32_t)(outputIndex), mRenderExtent,
		mFramebuffers, mRenderPass);
}

void GraphicsPipeline::cleanupPipeline(VkDevice logicalDevice)
{
	Pipeline::cleanupPipeline(logicalDevice);

	cleanupRenderPass(logicalDevice);
	cleanupFrambuffers(logicalDevice);
}

void GraphicsPipeline::cleanupRenderPass(VkDevice logicalDevice)
{
	if (mRenderPass != VK_NULL_HANDLE)
	{
		vkDestroyRenderPass(logicalDevice, mRenderPass, nullptr);
		mRenderPass = VK_NULL_HANDLE;
	}
}

void GraphicsPipeline::cleanupFrambuffers(VkDevice logicalDevice)
{
	for (VkFramebuffer framebuffer : mFramebuffers)
	{
		vkDestroyFramebuffer(logicalDevice, framebuffer, nullptr);
	}

	mFramebuffers.clear();
}

VkRenderPassBeginInfo GraphicsPipeline::getRenderPassBeginInfo(uint32_t framebufferIndex, VkExtent2D renderPassExtent,
	std::array<VkClearValue, 2> clearValues)
{
	VkRenderPassBeginInfo renderPassBeginInfo{};
	renderPassBeginInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	renderPassBeginInfo.renderPass = mRenderPass;
	renderPassBeginInfo.framebuffer = mFramebuffers[framebufferIndex];
	renderPassBeginInfo.renderArea.offset = { 0, 0 };
	renderPassBeginInfo.renderArea.extent = renderPassExtent;
	renderPassBeginInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
	renderPassBeginInfo.pClearValues = clearValues.data();

	return renderPassBeginInfo;
}

void GraphicsPipeline::bindPipeline(VkCommandBuffer commandBuffer)
{
	vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, mPipeline);
}

bool GraphicsPipeline::recordPipelineCommands(VkCommandBuffer commandBuffer, const Drawable* drawable, 
	VkImage& swapChainImage, VkImageView& swapChainImageView, uint32_t imageIndex, uint32_t currFrame, 
	void (__stdcall *fpCmdBeginRenderingKHR)(VkCommandBuffer, const VkRenderingInfo*),
	void (__stdcall *fpCmdEndRenderingKHR)(VkCommandBuffer))
{
	(void)swapChainImage;
	VkClearValue clearColor = { {{0.0f, 0.0f, 0.0f, 1.0f}} };
	VkClearValue clearDepth = { { 1.0f, 0 } };

	if (mDynamicRenderingEnabled)
	{
		std::vector<VkRenderingAttachmentInfoKHR> colorAttachmentInfo{};
		VkRenderingAttachmentInfoKHR depthAttachmentInfo{};

		//Handles manual image transitions for attachments when using dynamic rendering
		for (const PipelineAttachmentData& attachmentInfo : mAttachments)
		{
			transitionImageLayout(commandBuffer, attachmentInfo.image, attachmentInfo.oldLayout,
				attachmentInfo.newLayout, attachmentInfo.srcAccessMask, attachmentInfo.dstAccessMask, attachmentInfo.srcStageMask, 
				attachmentInfo.dstStageMask, attachmentInfo.aspectMask, attachmentInfo.mipLevels, nullptr);

			if (attachmentInfo.aspectMask & VK_IMAGE_ASPECT_DEPTH_BIT)
			{
				depthAttachmentInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO_KHR;
				depthAttachmentInfo.clearValue = attachmentInfo.clearValue;
				depthAttachmentInfo.loadOp = attachmentInfo.loadOp;
				depthAttachmentInfo.storeOp = attachmentInfo.storeOp;
				depthAttachmentInfo.imageLayout = attachmentInfo.imageLayout;
				depthAttachmentInfo.resolveImageLayout = attachmentInfo.resolveImageLayout;
				depthAttachmentInfo.imageView = attachmentInfo.imageView;
			}
			else 
			{
				VkRenderingAttachmentInfoKHR newAttachmentInfo = {};
				newAttachmentInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO_KHR;
				newAttachmentInfo.clearValue = attachmentInfo.clearValue;
				newAttachmentInfo.loadOp = attachmentInfo.loadOp;
				newAttachmentInfo.storeOp = attachmentInfo.storeOp;
				newAttachmentInfo.imageLayout = attachmentInfo.imageLayout;
				newAttachmentInfo.resolveMode = attachmentInfo.resolveMode;
				newAttachmentInfo.resolveImageLayout = attachmentInfo.resolveImageLayout;
				newAttachmentInfo.resolveImageView = attachmentInfo.resolveImageView;
				newAttachmentInfo.imageView = attachmentInfo.imageView;

				//Inserts appropriate swapchain imageview and msaa resolving
				if (attachmentInfo.outputToSwapchain)
				{
					if (mMSAA_PipelineSamples != VK_SAMPLE_COUNT_1_BIT)
					{
						newAttachmentInfo.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
						newAttachmentInfo.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
						newAttachmentInfo.resolveImageView = swapChainImageView;
						newAttachmentInfo.imageView = attachmentInfo.imageView;
					}
					else
					{
						newAttachmentInfo.imageView = swapChainImageView;
					}
				}

				colorAttachmentInfo.push_back(newAttachmentInfo);
			}
		}

		VkRenderingInfoKHR renderingInfo{};
		renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO_KHR;
		renderingInfo.colorAttachmentCount = static_cast<uint32_t>(colorAttachmentInfo.size());
		renderingInfo.pColorAttachments = colorAttachmentInfo.data();
		renderingInfo.renderArea.offset = { 0, 0 };
		renderingInfo.renderArea.extent = mRenderExtent;
		renderingInfo.layerCount = 1;
		renderingInfo.pDepthAttachment = &depthAttachmentInfo;
	
		fpCmdBeginRenderingKHR(commandBuffer, &renderingInfo);
	}
	else
	{
		VkRenderPassBeginInfo renderPassBeginInfo = getRenderPassBeginInfo(imageIndex, mRenderExtent,
			{ clearColor, clearDepth });

		vkCmdBeginRenderPass(commandBuffer, &renderPassBeginInfo, VK_SUBPASS_CONTENTS_INLINE);
	}

	VkViewport viewport{};
	viewport.x = 0.0f;
	viewport.y = 0.0f;
	viewport.width = static_cast<float>(mRenderExtent.width);
	viewport.height = static_cast<float>(mRenderExtent.height);
	viewport.minDepth = 0.0f;
	viewport.maxDepth = 1.0f;

	vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

	VkRect2D scissor{};
	scissor.offset = { 0, 0 };
	scissor.extent = mRenderExtent;

	vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

	drawable->draw(commandBuffer, currFrame);

	if (mDynamicRenderingEnabled)
	{
		fpCmdEndRenderingKHR(commandBuffer);
	}
	else
	{
		vkCmdEndRenderPass(commandBuffer);
	}

	return true;
}

//Inline one liners
bool GraphicsPipeline::dynamicRenderingEnabled() const { return mDynamicRenderingEnabled; }
VkRenderPass GraphicsPipeline::getRenderPass() const { return mRenderPass; }
bool GraphicsPipeline::noLoadedFramebuffers() const { return mFramebuffers.empty(); }
void GraphicsPipeline::updateRenderExtents(VkExtent2D newExtents) { mRenderExtent = newExtents; }

void GraphicsPipeline::updateAttachmentImages(std::vector<VkImage> newImages, std::vector<VkImageView> newImageViews) 
{ 
	for (size_t i = 0; i < mAttachments.size(); i++)
	{
		mAttachments[i].image = newImages[i];
		mAttachments[i].imageView = newImageViews[i];
	}
}