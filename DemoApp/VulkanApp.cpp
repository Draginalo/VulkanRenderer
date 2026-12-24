#include "VulkanApp.hpp"
#include <vulkan/vulkan.h>
#include <iostream>
#include <random>

#include <VulkanCore/Helpers/TextureImageHelpers.hpp>

bool VulkanApp::init(GLFWwindow* window)
{
	if (!mVM.initVulkan(window, FRAMES_IN_FLIGHT)) 
	{
		return false;
	}

	mShaders.push_back({});
	mVM.loadShaderModule("Assets/Shaders/ByteEncoded/RenderModel_VS.spv", mShaders.back().shaderModule);
	mShaders.back().stage = VK_SHADER_STAGE_VERTEX_BIT;

	mShaders.push_back({});
	mVM.loadShaderModule("Assets/Shaders/ByteEncoded/RenderModel_FS.spv", mShaders.back().shaderModule);
	mShaders.back().stage = VK_SHADER_STAGE_FRAGMENT_BIT;

	mShaders.push_back({});
	mVM.loadShaderModule("Assets/Shaders/ByteEncoded/RenderParticles_VS.spv", mShaders.back().shaderModule);
	mShaders.back().stage = VK_SHADER_STAGE_VERTEX_BIT;

	mShaders.push_back({});
	mVM.loadShaderModule("Assets/Shaders/ByteEncoded/RenderParticles_FS.spv", mShaders.back().shaderModule);
	mShaders.back().stage = VK_SHADER_STAGE_FRAGMENT_BIT;

	mShaders.push_back({});
	mVM.loadShaderModule("Assets/Shaders/ByteEncoded/ComputeParticles_CS.spv", mShaders.back().shaderModule);
	mShaders.back().stage = VK_SHADER_STAGE_COMPUTE_BIT;

	mDepthFormat = mVM.findDepthFormat();
	VkExtent2D swapChainExtent = mVM.getSwapChainExtent();

	//Creates global color and depth attachments
	VkImageCreateInfo imageCreateInfo{};
	imageCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
	imageCreateInfo.imageType = VK_IMAGE_TYPE_2D;
	imageCreateInfo.extent.width = swapChainExtent.width;
	imageCreateInfo.extent.height = swapChainExtent.height;
	imageCreateInfo.extent.depth = 1;
	imageCreateInfo.mipLevels = 1;
	imageCreateInfo.arrayLayers = 1;
	imageCreateInfo.format = mDepthFormat;
	imageCreateInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
	imageCreateInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	imageCreateInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
	imageCreateInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	imageCreateInfo.samples = mVM.getPhysicalDeviceManager().getMsaaSampleCount();

	mVM.createImageResources(imageCreateInfo, VK_IMAGE_ASPECT_DEPTH_BIT, mDepthImage, mDepthImageView, mDepthMemory);
	imageCreateInfo = {};

	imageCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
	imageCreateInfo.imageType = VK_IMAGE_TYPE_2D;
	imageCreateInfo.extent.width = swapChainExtent.width;
	imageCreateInfo.extent.height = swapChainExtent.height;
	imageCreateInfo.extent.depth = 1;
	imageCreateInfo.mipLevels = 1;
	imageCreateInfo.arrayLayers = 1;
	imageCreateInfo.format = mVM.getSwapChainImageFormat();
	imageCreateInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
	imageCreateInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	imageCreateInfo.usage = VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	imageCreateInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	imageCreateInfo.samples = mVM.getPhysicalDeviceManager().getMsaaSampleCount();

	mVM.createImageResources(imageCreateInfo, VK_IMAGE_ASPECT_COLOR_BIT, mMSAA_ColorImage, mMSAA_ColorImageView, mMSAA_ColorhMemory);

	mVM.createTextureResources("Assets/Models/Room/room.png", mTextureImage, mTextureImageView, mTextureSampler, mTextureMemory);

	mVM.loadMeshFromFile("Assets/Models/Room/room.obj", mHouseMesh);

	////Manual defining of the uniform descriptors for the pipelines to be used

	std::vector<UniformBufferDescriptor> scene1BuffDescriptors;

	//Defines model view projection uniform for the model in scene 1.
	// TODO: Make the VP part into a global uniform and then add a push constant for the model matrix of each model/GameObject
	UniformBufferDescriptor mvpDescriptor = UniformBufferDescriptor(0, VK_SHADER_STAGE_VERTEX_BIT, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
		FRAMES_IN_FLIGHT, true, sizeof(ModelViewProjectionUniformObject), &mMVP_UniformObject);
	scene1BuffDescriptors.push_back(mvpDescriptor);


	//Defines texture uniform descriptor for base material of the pipeline that will render the model
	std::vector<UniformImageDescriptor> scene1Material_ImgDescriptors;

	VkDescriptorImageInfo imageInfo{};
	imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	imageInfo.imageView = mTextureImageView;
	imageInfo.sampler = mTextureSampler;

	UniformImageDescriptor meshMaterialTextureDescriptor{};
	meshMaterialTextureDescriptor.setImageInfo(imageInfo);
	meshMaterialTextureDescriptor.setDstBinding(1);
	scene1Material_ImgDescriptors.push_back(meshMaterialTextureDescriptor);

	std::vector<UniformBufferDescriptor> scene2BuffComputeDescriptors;

	//Defines the uniform descriptor for delta time for the compute scene
	UniformBufferDescriptor dtDescriptor = UniformBufferDescriptor(0, VK_SHADER_STAGE_COMPUTE_BIT, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, FRAMES_IN_FLIGHT,
		true, sizeof(DeltaTimeUniformObject), &mDtUniformObject);
	scene2BuffComputeDescriptors.push_back(dtDescriptor);

	//Defines the descriptor for the previous compute particle data
	UniformBufferDescriptor prevParticleDescriptor{};
	if (FRAMES_IN_FLIGHT == 1)
	{
		prevParticleDescriptor = UniformBufferDescriptor(1, VK_SHADER_STAGE_COMPUTE_BIT,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, FRAMES_IN_FLIGHT, true, sizeof(Particle2D) * PARTICLE_COUNT);
	}
	else
	{
		prevParticleDescriptor = UniformBufferDescriptor(1, VK_SHADER_STAGE_COMPUTE_BIT,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, FRAMES_IN_FLIGHT, true, sizeof(Particle2D) * PARTICLE_COUNT, nullptr, true);
	}

	scene2BuffComputeDescriptors.push_back(prevParticleDescriptor);

	//Defines the descriptor for the current particle data
	UniformBufferDescriptor currParticleDescriptor = UniformBufferDescriptor(2, VK_SHADER_STAGE_COMPUTE_BIT,
		VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, FRAMES_IN_FLIGHT, true, sizeof(Particle2D) * PARTICLE_COUNT);
	scene2BuffComputeDescriptors.push_back(currParticleDescriptor);

	//TODO: Need to fix issue where pipeline references to desciptor sets become dangling references if a 
	// descriptor set is added (all descriptor sets need to be added before references are to be set)
	std::vector<AddDescriptorSetData> descriptorSetAddData = {
		{ scene1BuffDescriptors, scene1Material_ImgDescriptors },
		{ scene2BuffComputeDescriptors, {} }
	};

	mVM.loadDescriptorSets(descriptorSetAddData, FRAMES_IN_FLIGHT);

	//Creates scene 1 graphics pipeline and saves it as a pointer to load and create it's data
	mGraphicsPipelineStorageList.push_back({});
	GraphicsPipeline& scene1GraphicsPipeline = mGraphicsPipelineStorageList.back();

	scene1GraphicsPipeline.setPipelineDescriptorSets({ mVM.getUniformDescriptorManager().getDescriptorSetByIndex(0)});

	//Creates scene 2 graphics pipeline and saves it as a pointer to load and create it's data
	mGraphicsPipelineStorageList.push_back({});

	//Creates scene 2 compute pipeline and saves it as a pointer to load and create it's data
	mComputePipelineStorageList.push_back({});
	ComputePipeline& scene2ComputePipeline = mComputePipelineStorageList.back();
	scene2ComputePipeline.setPipelineDescriptorSets({ mVM.getUniformDescriptorManager().getDescriptorSetByIndex(1) });

	std::vector<PipelineAttachmentData> attachmentData = {};

	PipelineAttachmentData nextAttachmentData = {};
	nextAttachmentData.outputToSwapchain = true;
	nextAttachmentData.image = mMSAA_ColorImage;
	nextAttachmentData.imageView = mMSAA_ColorImageView;
	nextAttachmentData.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	nextAttachmentData.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
	nextAttachmentData.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	nextAttachmentData.clearValue = { {{0.0f, 0.0f, 0.0f, 1.0f}} };
	nextAttachmentData.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	nextAttachmentData.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	nextAttachmentData.srcAccessMask = VK_ACCESS_2_NONE;
	nextAttachmentData.dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT;
	nextAttachmentData.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
	nextAttachmentData.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
	nextAttachmentData.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	nextAttachmentData.mipLevels = 1;
	nextAttachmentData.format = mVM.getSwapChainImageFormat();

	attachmentData.push_back(nextAttachmentData);

	nextAttachmentData = {};
	nextAttachmentData.image = mDepthImage;
	nextAttachmentData.imageView = mDepthImageView;
	nextAttachmentData.clearValue = { {{ 1.0f, 0 }} };
	nextAttachmentData.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
	nextAttachmentData.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
	nextAttachmentData.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
	nextAttachmentData.resolveImageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
	nextAttachmentData.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	nextAttachmentData.newLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
	nextAttachmentData.srcAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
	nextAttachmentData.dstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
	nextAttachmentData.srcStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
	nextAttachmentData.dstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
	nextAttachmentData.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
	nextAttachmentData.mipLevels = 1;
	nextAttachmentData.format = mDepthFormat;

	attachmentData.push_back(nextAttachmentData);

	std::array<ShaderData, 2> gp1Shaders = { mShaders[0], mShaders[1] };

	//Defiens config values for scene 1 graphics pipeline creation, including shaders and the vertex input data for the vertex shader
	ConfigurablePipelineValues configValues{};
	configValues.samples = mVM.getPhysicalDeviceManager().getMsaaSampleCount();
	configValues.primitiveTopology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
	configValues.depthWriteEnabled = true;
	configValues.attachmentData = attachmentData;
	configValues.pShaderStages = gp1Shaders.data();
	configValues.shaderStages = static_cast<uint32_t>(gp1Shaders.size());

	VertexInputData vertexInputInfo = mHouseMesh.getVertexInputData();

	mGraphicsPipelineStorageList[0].createPipeline(mVM.getLogicalDevice(), swapChainExtent, configValues, vertexInputInfo,
		mVM.getSwapChainImageViews(), mVM.getUsingDynamicRendering());

	std::array<ShaderData, 2> gp2Shaders = { mShaders[2], mShaders[3] };

	//Defiens config values for scene 2 graphics pipeline creation
	configValues = {};
	configValues.samples = mVM.getPhysicalDeviceManager().getMsaaSampleCount();
	configValues.primitiveTopology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
	configValues.depthWriteEnabled = false;
	configValues.attachmentData = attachmentData;
	configValues.pShaderStages = gp2Shaders.data();
	configValues.shaderStages = static_cast<uint32_t>(gp2Shaders.size());

	vertexInputInfo = Particle2D::getParticleInputData();

	mGraphicsPipelineStorageList[1].createPipeline(mVM.getLogicalDevice(), swapChainExtent, configValues,
		vertexInputInfo, mVM.getSwapChainImageViews(), mVM.getUsingDynamicRendering());

	//Creates scene 2 compute pipeline
	mComputePipelineStorageList[0].creatPipeline(mVM.getLogicalDevice(), mShaders[4].shaderModule, 
		glm::uvec3(PARTICLE_COUNT, 1, 1), glm::uvec3(256, 1, 1));

	BufferDrawerData particleDrawData{};
	particleDrawData.numVertices = PARTICLE_COUNT;

	const std::vector<VkBuffer>& buffs = mVM.getUniformDescriptorManager().getPipelineDescriptorSSBO();
	for (const VkBuffer& buff : buffs)
	{
		//Offset is 0 despite curr buffer being second binding because prev buffer reuses curr allocation from a previous frame
		particleDrawData.buffDescriptors_FiF.push_back(
			{ buff, FRAMES_IN_FLIGHT == 1 ? sizeof(Particle2D) * PARTICLE_COUNT : 0, sizeof(Particle2D) * PARTICLE_COUNT });
	}

	mParticleDrawer.setBufferDrawData(particleDrawData);

	//Marks the scene 2 graphics pipeline to depend on the scene 2 compute pipeline because it renders the particles after the 
	// compute pipeline modifies them (TODO: Make this automatically detected)
	PipelineDependencyInfo depInfo{};
	depInfo.dependsOnPipeline = &mComputePipelineStorageList[0];
	mGraphicsPipelineStorageList[1].setDependencyInfo(depInfo);

	mHouseMat = { &mGraphicsPipelineStorageList[0] };
	mParticlesMat = { &mGraphicsPipelineStorageList[1] };
	mComputeParticlesMat = { &mComputePipelineStorageList[0] };
	mHouseGameObject = GameObject(&mHouseMat, &mHouseMesh);

	//Configure drawable data for scenes
	std::vector<DrawableData> scene1DrawablesData =
	{
		//Adds game object as a drawable to render
		{ mHouseGameObject.getMesh(), mHouseGameObject.getMaterial()},
	};

	std::vector<DrawableData> scene2DrawablesData =
	{
		//Compute pass for computing particles, followed by graphics pass for rendering particles (ordered when building render tree
		// from established dependency on graphics pass depending on compute pass)
		{ nullptr, &mComputeParticlesMat},
		{ &mParticleDrawer, &mParticlesMat},
	};

	mScenes.push_back({ "Render Model",scene1DrawablesData,  MODEL, true });
	mScenes.push_back({ "Render Particles", scene2DrawablesData, PARTICLES, false });

	//Loads current scene by building the render graph tree with that scene's drawables
	mSelectedScene = mScenes[mCurrScene];
	mVM.getRenderGraph().buildRenderTree(mScenes[mCurrScene].sceneGameObjects);

	//Fills initial particle data
	std::vector<Particle2D> particles(PARTICLE_COUNT);

	std::default_random_engine rngEngine((unsigned)time(nullptr));
	std::uniform_real_distribution<float> rngRange(0.0f, 1.0f);

	for (uint32_t i = 0; i < PARTICLE_COUNT; i++)
	{
		float r = static_cast<float>(0.25 * sqrt(rngRange(rngEngine)));
		float theta = static_cast<float>(rngRange(rngEngine) * 2.0 * 3.14159f);
		float x = r * cos(theta) * ((float)swapChainExtent.height / (float)swapChainExtent.width);
		float y = r * sin(theta);
		particles[i].position = glm::vec2(x, y);
		particles[i].velocity = glm::normalize(particles[i].position) * 0.00025f * (rngRange(rngEngine) + 0.3f);
		particles[i].color = glm::vec3(rngRange(rngEngine), rngRange(rngEngine), rngRange(rngEngine));
	}

	for (uint32_t i = 0; i < FRAMES_IN_FLIGHT; i++)
	{
		mVM.getUniformDescriptorManager().addDataToSSBOs(mVM.getLogicalDevice(), particles.data(),
			mComputePipelineStorageList[0].getPipelineBufferDescriptor(0, 2), i);
	}

	if (FRAMES_IN_FLIGHT == 1)
	{
		mVM.getUniformDescriptorManager().addDataToSSBOs(mVM.getLogicalDevice(), particles.data(),
			mComputePipelineStorageList[0].getPipelineBufferDescriptor(0, 1), 0);
	}

	mVM.setUpdateGUICallback([this]() { updateGUI(); });

	return true;
}

bool VulkanApp::drawFrame(float dt)
{
	//Updating of global uniforms
	mDtUniformObject.dt = dt;

	static std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();
	std::chrono::steady_clock::time_point currentTime = std::chrono::steady_clock::now();

	float time = std::chrono::duration<float, std::chrono::seconds::period>(startTime - currentTime).count();

	mMVP_UniformObject.model = glm::rotate(glm::mat4(1.0f), time * glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f));
	mMVP_UniformObject.view = glm::lookAt(glm::vec3(2.0f, 2.0f, 2.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f));
	mMVP_UniformObject.proj = glm::perspective(glm::radians(45.0f), (float)mVM.getSwapChainExtent().width / (float)mVM.getSwapChainExtent().height, 0.1f, 10.0f);
	mMVP_UniformObject.proj[1][1] *= -1;


	if (mCurrScene == 1 && FRAMES_IN_FLIGHT == 1)
	{
		VkDescriptorBufferInfo prevBuff = mComputePipelineStorageList[0].getPipelineBufferDescriptor(0, 1)->getBufferInfo(0);
		VkDescriptorBufferInfo currBuff = mComputePipelineStorageList[0].getPipelineBufferDescriptor(0, 2)->getBufferInfo(0);
		mVM.getUniformDescriptorManager().setDescriptorSetBufferInfo(1, 1, currBuff, 0);
		mVM.getUniformDescriptorManager().setDescriptorSetBufferInfo(1, 2, prevBuff, 0);

		std::vector<VkWriteDescriptorSet> descriptorWrites = {};
		for (const UniformBufferDescriptor& buffDes : mVM.getUniformDescriptorManager().getDescriptorSetByIndex(1)->getUniformBufferDescriptors())
		{
			descriptorWrites.push_back(buffDes.getWriteDescriptorSet(*mVM.getUniformDescriptorManager().getDescriptorSetByIndex(1)->getDescriptorSet(0), 0));
		}

		for (const UniformImageDescriptor& imgDes : mVM.getUniformDescriptorManager().getDescriptorSetByIndex(1)->getUniformImageDescriptors())
		{
			descriptorWrites.push_back(imgDes.getWriteDescriptorSet(*mVM.getUniformDescriptorManager().getDescriptorSetByIndex(1)->getDescriptorSet(0), 0));
		}

		vkUpdateDescriptorSets(mVM.getLogicalDevice(), static_cast<uint32_t>(descriptorWrites.size()), descriptorWrites.data(), 0, nullptr);

		//Updates the new curr buffer to draw from
		BufferDrawerData particleDrawData{};
		particleDrawData.numVertices = PARTICLE_COUNT;

		const std::vector<VkBuffer>& buffs = mVM.getUniformDescriptorManager().getPipelineDescriptorSSBO();
		for (const VkBuffer& buff : buffs)
		{
			uint32_t offset = mParticleDrawer.getBufferDescriptorInfo(0).offset == 0 ? sizeof(Particle2D) * PARTICLE_COUNT : 0;
			particleDrawData.buffDescriptors_FiF.push_back({ buff, offset, sizeof(Particle2D) * PARTICLE_COUNT });
		}

		mParticleDrawer.setBufferDrawData(particleDrawData);

		//Updates buffer dependencies
		mVM.getRenderGraph().handleRegisterDrawableDependencyData({ &mParticleDrawer, &mParticlesMat });
	}


	VulkanManager::DrawResult res = mVM.drawFrame();

	if (res == VulkanManager::NEED_TO_RELOAD)
	{
		for (GraphicsPipeline& graphicsPipeline : mGraphicsPipelineStorageList)
		{
			graphicsPipeline.cleanupFrambuffers(mVM.getLogicalDevice());
		}

		vkDestroyImageView(mVM.getLogicalDevice(), mDepthImageView, nullptr);
		vkDestroyImage(mVM.getLogicalDevice(), mDepthImage, nullptr);
		vkFreeMemory(mVM.getLogicalDevice(), mDepthMemory, nullptr);

		vkDestroyImageView(mVM.getLogicalDevice(), mMSAA_ColorImageView, nullptr);
		vkDestroyImage(mVM.getLogicalDevice(), mMSAA_ColorImage, nullptr);
		vkFreeMemory(mVM.getLogicalDevice(), mMSAA_ColorhMemory, nullptr);

		VkExtent2D swapChainExtent = mVM.getSwapChainExtent();

		//Creates global color and depth attachments
		VkImageCreateInfo imageCreateInfo{};
		imageCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
		imageCreateInfo.imageType = VK_IMAGE_TYPE_2D;
		imageCreateInfo.extent.width = swapChainExtent.width;
		imageCreateInfo.extent.height = swapChainExtent.height;
		imageCreateInfo.extent.depth = 1;
		imageCreateInfo.mipLevels = 1;
		imageCreateInfo.arrayLayers = 1;
		imageCreateInfo.format = mDepthFormat;
		imageCreateInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
		imageCreateInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		imageCreateInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
		imageCreateInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
		imageCreateInfo.samples = mVM.getPhysicalDeviceManager().getMsaaSampleCount();

		mVM.createImageResources(imageCreateInfo, VK_IMAGE_ASPECT_DEPTH_BIT, mDepthImage, mDepthImageView, mDepthMemory);

		imageCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
		imageCreateInfo.imageType = VK_IMAGE_TYPE_2D;
		imageCreateInfo.extent.width = swapChainExtent.width;
		imageCreateInfo.extent.height = swapChainExtent.height;
		imageCreateInfo.extent.depth = 1;
		imageCreateInfo.mipLevels = 1;
		imageCreateInfo.arrayLayers = 1;
		imageCreateInfo.format = mVM.getSwapChainImageFormat();
		imageCreateInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
		imageCreateInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		imageCreateInfo.usage = VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
		imageCreateInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
		imageCreateInfo.samples = mVM.getPhysicalDeviceManager().getMsaaSampleCount();

		mVM.createImageResources(imageCreateInfo, VK_IMAGE_ASPECT_COLOR_BIT, mMSAA_ColorImage, mMSAA_ColorImageView, mMSAA_ColorhMemory);


		for (GraphicsPipeline& graphicsPipeline : mGraphicsPipelineStorageList)
		{
			graphicsPipeline.updateRenderExtents(swapChainExtent);
			graphicsPipeline.updateAttachmentImages({ mMSAA_ColorImage, mDepthImage }, { mMSAA_ColorImageView, mDepthImageView });

			if (!mVM.getUsingDynamicRendering())
			{
				graphicsPipeline.createPipelineFramebuffers(mVM.getLogicalDevice(), mVM.getSwapChainImageViews());
			}
		}
	}
	else if (res == VulkanManager::FAILED) { return false; }

	handlePipelineChanges();

	return true;
}

void VulkanApp::handlePipelineChanges()
{
	//Waits for device to finish up before switching scene
	vkDeviceWaitIdle(mVM.getLogicalDevice());

	if (mSwapScenesTriggered)
	{
		for (const DrawableData& drawableData : mScenes[mCurrScene].sceneGameObjects)
		{
			mVM.getRenderGraph().removeDrawableFromRenderTree(drawableData);
		}

		mScenes[mCurrScene].selected = false;

		mCurrScene++;
		if (mCurrScene == mScenes.size()) { mCurrScene = 0; }

		mVM.getRenderGraph().buildRenderTree(mScenes[mCurrScene].sceneGameObjects);
		mScenes[mCurrScene].selected = true;

		mSwapScenesTriggered = false;
	}

	if (mSwitchingRenderMethod)
	{
		mVM.setUsingDynamicRendering(!mVM.getUsingDynamicRendering());

		for (GraphicsPipeline& graphicsPipeline : mGraphicsPipelineStorageList)
		{
			graphicsPipeline.cleanupFrambuffers(mVM.getLogicalDevice());
			graphicsPipeline.cleanupRenderPass(mVM.getLogicalDevice());
			vkDestroyPipeline(mVM.getLogicalDevice(), graphicsPipeline.getPipeline(), nullptr);
			vkDestroyPipelineLayout(mVM.getLogicalDevice(), graphicsPipeline.getPipelineLayout(), nullptr);
		}

		std::vector<PipelineAttachmentData> attachmentData = {};

		PipelineAttachmentData nextAttachmentData = {};
		nextAttachmentData.outputToSwapchain = true;
		nextAttachmentData.image = mMSAA_ColorImage;
		nextAttachmentData.imageView = mMSAA_ColorImageView;
		nextAttachmentData.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		nextAttachmentData.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		nextAttachmentData.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		nextAttachmentData.clearValue = { {{0.0f, 0.0f, 0.0f, 1.0f}} };
		nextAttachmentData.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		nextAttachmentData.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		nextAttachmentData.srcAccessMask = VK_ACCESS_2_NONE;
		nextAttachmentData.dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT;
		nextAttachmentData.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
		nextAttachmentData.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
		nextAttachmentData.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		nextAttachmentData.mipLevels = 1;
		nextAttachmentData.format = mVM.getSwapChainImageFormat();

		attachmentData.push_back(nextAttachmentData);

		nextAttachmentData = {};
		nextAttachmentData.image = mDepthImage;
		nextAttachmentData.imageView = mDepthImageView;
		nextAttachmentData.clearValue = { {{ 1.0f, 0 }} };
		nextAttachmentData.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		nextAttachmentData.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		nextAttachmentData.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
		nextAttachmentData.resolveImageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
		nextAttachmentData.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		nextAttachmentData.newLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
		nextAttachmentData.srcAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		nextAttachmentData.dstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		nextAttachmentData.srcStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
		nextAttachmentData.dstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
		nextAttachmentData.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
		nextAttachmentData.mipLevels = 1;
		nextAttachmentData.format = mDepthFormat;

		attachmentData.push_back(nextAttachmentData);

		std::array<ShaderData, 2> gp1Shaders = { mShaders[0], mShaders[1] };

		//Defiens config values for scene 1 graphics pipeline creation, including shaders and the vertex input data for the vertex shader
		ConfigurablePipelineValues configValues{};
		configValues.samples = mVM.getPhysicalDeviceManager().getMsaaSampleCount();
		configValues.primitiveTopology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
		configValues.depthWriteEnabled = true;
		configValues.attachmentData = attachmentData;
		configValues.pShaderStages = gp1Shaders.data();
		configValues.shaderStages = static_cast<uint32_t>(gp1Shaders.size());

		VkExtent2D swapChainExtent = mVM.getSwapChainExtent();
		VertexInputData vertexInputInfo = mHouseMesh.getVertexInputData();

		mGraphicsPipelineStorageList[0].createPipeline(mVM.getLogicalDevice(), swapChainExtent, configValues, vertexInputInfo,
			mVM.getSwapChainImageViews(), mVM.getUsingDynamicRendering());

		std::array<ShaderData, 2> gp2Shaders = { mShaders[2], mShaders[3] };

		//Defiens config values for scene 2 graphics pipeline creation
		configValues = {};
		configValues.samples = mVM.getPhysicalDeviceManager().getMsaaSampleCount();
		configValues.primitiveTopology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
		configValues.depthWriteEnabled = false;
		configValues.attachmentData = attachmentData;
		configValues.pShaderStages = gp2Shaders.data();
		configValues.shaderStages = static_cast<uint32_t>(gp2Shaders.size());

		vertexInputInfo = Particle2D::getParticleInputData();

		mGraphicsPipelineStorageList[1].createPipeline(mVM.getLogicalDevice(), swapChainExtent, configValues,
			vertexInputInfo, mVM.getSwapChainImageViews(), mVM.getUsingDynamicRendering());

		mSwitchingRenderMethod = false;
	}
}

void VulkanApp::updateGUI()
{
	ImGui_ImplVulkan_NewFrame();
	ImGui_ImplGlfw_NewFrame();

	ImGui::NewFrame();

	ImGui::Begin("DEBUG");

	if (ImGui::BeginCombo("Select Scene", mSelectedScene.name))
	{
		for (SceneData scene : mScenes)
		{
			if (ImGui::Selectable(scene.name, &scene.selected))
			{
				mSelectedScene = scene;
				mSwapScenesTriggered = true;
			}
		}
		ImGui::EndCombo();
	}

	if (ImGui::Checkbox("Using Dynamic Rendering", &mUsingDynamicRenderingForGUI))
	{
		mSwitchingRenderMethod = true;
	}

	ImGui::End();
}

void VulkanApp::cleanup()
{
	for (size_t i = 0; i < mShaders.size(); i++)
	{
		vkDestroyShaderModule(mVM.getLogicalDevice(), mShaders[i].shaderModule, nullptr);
	}

	vkDestroySampler(mVM.getLogicalDevice(), mTextureSampler, nullptr);
	vkDestroyImageView(mVM.getLogicalDevice(), mTextureImageView, nullptr);
	vkDestroyImage(mVM.getLogicalDevice(), mTextureImage, nullptr);
	vkFreeMemory(mVM.getLogicalDevice(), mTextureMemory, nullptr);

	mHouseMesh.cleanupBuffers(mVM.getLogicalDevice());

	vkDestroyImageView(mVM.getLogicalDevice(), mDepthImageView, nullptr);
	vkDestroyImage(mVM.getLogicalDevice(), mDepthImage, nullptr);
	vkFreeMemory(mVM.getLogicalDevice(), mDepthMemory, nullptr);

	vkDestroyImageView(mVM.getLogicalDevice(), mMSAA_ColorImageView, nullptr);
	vkDestroyImage(mVM.getLogicalDevice(), mMSAA_ColorImage, nullptr);
	vkFreeMemory(mVM.getLogicalDevice(), mMSAA_ColorhMemory, nullptr);

	for (Pipeline& pipeline : mGraphicsPipelineStorageList)
	{
		pipeline.cleanupPipeline(mVM.getLogicalDevice());
	}

	for (Pipeline& pipeline : mComputePipelineStorageList)
	{
		pipeline.cleanupPipeline(mVM.getLogicalDevice());
	}
}

VulkanApp::~VulkanApp()
{
	cleanup();
}