#include "VulkanCore/GUIHandler.hpp"
#include "VulkanCore/VulkanManager.hpp"
#include "VulkanCore/Helpers/BufferHelpers.hpp"

void GUIHandler::init(GLFWwindow* window, const VulkanManager* vulkanManager)
{
	mOwningDevice = vulkanManager->getLogicalDevice();
	allocateGUIResources(vulkanManager);
	initImGUI(window, vulkanManager);
}

void GUIHandler::initImGUI(GLFWwindow* window, const VulkanManager* vulkanManager)
{
	ImGui::CreateContext();

	int width, height;
	glfwGetFramebufferSize(window, &width, &height);

	ImGuiIO& io = ImGui::GetIO();
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableSetMousePos;
	io.DisplaySize.x = (float)width;
	io.DisplaySize.y = (float)height;

	if (io.BackendPlatformUserData == nullptr)
	{
		ImGui_ImplGlfw_InitForVulkan(window, true);
	}

	VkFormat colorFormat = vulkanManager->getSwapChainImageFormat();
	ImGui_ImplVulkan_PipelineInfo pipelineInfo{};
	pipelineInfo.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
	pipelineInfo.PipelineRenderingCreateInfo = { VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO };
	pipelineInfo.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
	pipelineInfo.PipelineRenderingCreateInfo.pColorAttachmentFormats = &colorFormat;
	pipelineInfo.Subpass = 0;

	if (!vulkanManager->getUsingDynamicRendering())
	{
		pipelineInfo.RenderPass = mImGUIRenderPass;
	}

	SwapChainSupportDetails swapChainSupportDetails = vulkanManager->getPhysicalDeviceManager().getSwapChainDetails(
		vulkanManager->getPhysicalDeviceManager().getPhysicalDevice(), vulkanManager->getSurface());

	uint32_t imageCount = swapChainSupportDetails.capabilities.minImageCount + 1;
	if (swapChainSupportDetails.capabilities.maxImageCount > 0 && imageCount > swapChainSupportDetails.capabilities.maxImageCount)
	{
		imageCount = swapChainSupportDetails.capabilities.maxImageCount;
	}

	imageCount = swapChainSupportDetails.capabilities.minImageCount;

	ImGui_ImplVulkan_InitInfo initInfo = {};
	initInfo.Instance = vulkanManager->getInstance();
	initInfo.PhysicalDevice = vulkanManager->getPhysicalDeviceManager().getPhysicalDevice();
	initInfo.Device = vulkanManager->getLogicalDevice();
	initInfo.Queue = vulkanManager->getGraphicsQueue();
	initInfo.DescriptorPool = mImGuiDescriptorPool;
	initInfo.MinImageCount = swapChainSupportDetails.capabilities.minImageCount;
	initInfo.ImageCount = imageCount;
	initInfo.UseDynamicRendering = vulkanManager->getUsingDynamicRendering();
	initInfo.PipelineInfoMain = pipelineInfo;

	ImGui_ImplVulkan_Init(&initInfo);
}

void GUIHandler::allocateGUIResources(const VulkanManager* vulkanManager)
{
	createGUIRenderPassData(vulkanManager->getLogicalDevice(), vulkanManager->getSwapChainImageFormat(),
		vulkanManager->getSwapChainExtent(), vulkanManager->getSwapChainImageViews());

	std::vector<VkDescriptorPoolSize> poolSizes =
	{
		{ VK_DESCRIPTOR_TYPE_SAMPLER, 1000 },
		{ VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1000 },
		{ VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1000 },
		{ VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1000 },
		{ VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1000 },
		{ VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 1000 },
		{ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1000 },
		{ VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1000 },
		{ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1000 },
		{ VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1000 },
		{ VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1000 }
	};

	VkDescriptorPoolCreateInfo poolCreateInfo{};
	poolCreateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
	poolCreateInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
	poolCreateInfo.maxSets = 1000;
	poolCreateInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
	poolCreateInfo.pPoolSizes = poolSizes.data();

	if (vkCreateDescriptorPool(vulkanManager->getLogicalDevice(), &poolCreateInfo, nullptr, &mImGuiDescriptorPool) != VK_SUCCESS)
	{
		throw std::runtime_error("Failed to make ImGui descriptor pool...");
	}
}

bool GUIHandler::createGUIRenderPassData(VkDevice logicalDevice, VkFormat colorFormat, VkExtent2D renderExtent,
	const std::vector<VkImageView>& swapChainImageViews)
{
	VkAttachmentDescription colorAttachment{};
	colorAttachment.format = colorFormat;
	colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
	colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
	colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
	colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
	colorAttachment.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

	VkAttachmentReference colorAttachmentRef{};
	colorAttachmentRef.attachment = 0;
	colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

	VkSubpassDescription subPassDescription{};
	subPassDescription.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	subPassDescription.colorAttachmentCount = 1;
	subPassDescription.pColorAttachments = &colorAttachmentRef;

	//Dependencies to only allow image transitions to happen after the image has been retreived
	VkSubpassDependency subPassDepedency{};
	subPassDepedency.srcSubpass = VK_SUBPASS_EXTERNAL;
	subPassDepedency.dstSubpass = 0;
	subPassDepedency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	subPassDepedency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	subPassDepedency.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
	subPassDepedency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

	std::array<VkAttachmentDescription, 1> attachmentDescriptions = { colorAttachment };
	VkRenderPassCreateInfo renderPassCreateInfo{};
	renderPassCreateInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
	renderPassCreateInfo.attachmentCount = static_cast<uint32_t>(attachmentDescriptions.size());
	renderPassCreateInfo.pAttachments = attachmentDescriptions.data();
	renderPassCreateInfo.subpassCount = 1;
	renderPassCreateInfo.pSubpasses = &subPassDescription;
	renderPassCreateInfo.dependencyCount = 1;
	renderPassCreateInfo.pDependencies = &subPassDepedency;

	if (vkCreateRenderPass(logicalDevice, &renderPassCreateInfo, nullptr, &mImGUIRenderPass) != VK_SUCCESS)
	{
		std::cout << "\nFailed to create render pass..." << std::endl;
		return false;
	}

	std::array<VkImageView, 1> attachments = { VK_NULL_HANDLE };
	return createFramebuffers(logicalDevice, swapChainImageViews, attachments.data(), (uint32_t)attachments.size(),
		0, renderExtent, mImGUIFramebuffers, mImGUIRenderPass);
}

void GUIHandler::reloadGUI(GLFWwindow* window, const VulkanManager* vulkanManager)
{
	shutDownGUI();
	initImGUI(window, vulkanManager);
}

void GUIHandler::changeGUIRenderExtent(VkExtent2D extent, VkDevice logicalDevice, const std::vector<VkImageView>& swapChainImageViews)
{
	for (VkFramebuffer framebuffer : mImGUIFramebuffers)
	{
		vkDestroyFramebuffer(mOwningDevice, framebuffer, nullptr);
	}

	mImGUIFramebuffers.clear();

	std::array<VkImageView, 1> attachments = { VK_NULL_HANDLE };
    createFramebuffers(logicalDevice, swapChainImageViews, attachments.data(), (uint32_t)attachments.size(),
		0, extent, mImGUIFramebuffers, mImGUIRenderPass);
}

void GUIHandler::shutDownGUI()
{
	vkDeviceWaitIdle(mOwningDevice);
	ImGui_ImplVulkan_Shutdown();
}

void GUIHandler::cleanupGUI()
{
	shutDownGUI();

	if (mOwningDevice == nullptr) { return; }

	for (VkFramebuffer framebuffer : mImGUIFramebuffers)
	{
		vkDestroyFramebuffer(mOwningDevice, framebuffer, nullptr);
	}

	mImGUIFramebuffers.clear();

	if (mImGUIRenderPass != VK_NULL_HANDLE)
	{
		vkDestroyRenderPass(mOwningDevice, mImGUIRenderPass, nullptr);
		mImGUIRenderPass = VK_NULL_HANDLE;
	}

	vkDestroyDescriptorPool(mOwningDevice, mImGuiDescriptorPool, nullptr);
}

void GUIHandler::renderGUI_DynamicRender(VkCommandBuffer commandBuffer, VkExtent2D renderExtent,
	VkImageView dtsImageView, void(__stdcall* fpCmdBeginRenderingKHR)(VkCommandBuffer, const VkRenderingInfo*),
	void(__stdcall* fpCmdEndRenderingKHR)(VkCommandBuffer))
{
	ImGui::Render();

	VkClearValue clearColor = { {{0.0f, 0.0f, 0.0f, 1.0f}} };
	VkRenderingAttachmentInfoKHR colorAttachmentInfo{};
	colorAttachmentInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO_KHR;
	colorAttachmentInfo.clearValue = clearColor;
	colorAttachmentInfo.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
	colorAttachmentInfo.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	colorAttachmentInfo.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	colorAttachmentInfo.imageView = dtsImageView;

	VkRenderingInfoKHR renderingInfo{};
	renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO_KHR;
	renderingInfo.colorAttachmentCount = 1;
	renderingInfo.pColorAttachments = &colorAttachmentInfo;
	renderingInfo.renderArea.offset = { 0, 0 };
	renderingInfo.renderArea.extent = renderExtent;
	renderingInfo.layerCount = 1;

	fpCmdBeginRenderingKHR(commandBuffer, &renderingInfo);

	ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), commandBuffer, VK_NULL_HANDLE);

	fpCmdEndRenderingKHR(commandBuffer);
}

void GUIHandler::renderGUI(VkCommandBuffer commandBuffer, uint32_t framebufferIndex, VkExtent2D renderExtent)
{
	ImGui::Render();

	VkRenderPassBeginInfo renderPassBeginInfo{};
	renderPassBeginInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	renderPassBeginInfo.renderPass = mImGUIRenderPass;
	renderPassBeginInfo.framebuffer = mImGUIFramebuffers[framebufferIndex];
	renderPassBeginInfo.renderArea.offset = { 0, 0 };
	renderPassBeginInfo.renderArea.extent = renderExtent;

	vkCmdBeginRenderPass(commandBuffer, &renderPassBeginInfo, VK_SUBPASS_CONTENTS_INLINE);

	ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), commandBuffer);

	vkCmdEndRenderPass(commandBuffer);
}