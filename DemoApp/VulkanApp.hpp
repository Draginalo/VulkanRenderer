#pragma once

#include "VulkanCore/VulkanManager.hpp"

class VulkanApp
{
public:
	bool init(GLFWwindow* window);

	bool drawFrame(float dt);
	void updateGUI();

	void cleanup();

	VulkanApp() = default;
	~VulkanApp();
	VulkanApp(const VulkanApp&) = default;
	VulkanApp(VulkanApp&&) = default;
	VulkanApp& operator=(VulkanApp&& other) = delete;
	VulkanApp& operator=(const VulkanApp& other) = delete;
private:
	void handlePipelineChanges();

	ModelViewProjectionUniformObject mMVP_UniformObject{};

	Model mHouseModel{};

	VulkanManager mVM;

	BufferDrawer mParticleDrawer{};

	GameObject mHouseGameObject{};
	Material mHouseMat{};
	Material mParticlesMat{};
	Material mComputeParticlesMat{};

	RenderNode mpParticleDrawableNode;

	//Scene data for managing which scenes to render
	std::vector<SceneData> mScenes{};
	SceneData mSelectedScene{};

	std::vector<GraphicsPipeline> mGraphicsPipelineStorageList{};
	std::vector<ComputePipeline> mComputePipelineStorageList{};
	std::vector<ShaderData> mShaders{};

	//Main depth attachment data
	VkImage mDepthImage = VK_NULL_HANDLE;
	VkDeviceMemory mDepthMemory = VK_NULL_HANDLE;
	VkImageView mDepthImageView = VK_NULL_HANDLE;

	//Main color attachment for MSAA
	VkImage mMSAA_ColorImage = VK_NULL_HANDLE;
	VkDeviceMemory mMSAA_ColorhMemory = VK_NULL_HANDLE;
	VkImageView mMSAA_ColorImageView = VK_NULL_HANDLE;

	//Main texture image data
	VkImage mTextureImage = VK_NULL_HANDLE;
	VkImageView mTextureImageView = VK_NULL_HANDLE;
	VkDeviceMemory mTextureMemory = VK_NULL_HANDLE;
	VkSampler mTextureSampler = VK_NULL_HANDLE;

	VkFormat mDepthFormat{};

	DeltaTimeUniformObject mDtUniformObject{};

	uint32_t mPrevParticlesDesHandle = 0;
	uint32_t mCurrParticlesDesHandle = 0;
	uint32_t mParticleDesSetHandle = 0;
	uint32_t mModelDesSetHandle = 0;

	const uint32_t FRAMES_IN_FLIGHT = 2;
	const uint32_t PARTICLE_COUNT = 256000;
	uint32_t mCurrScene = 0;

	bool mSwapScenesTriggered = false;
	bool mSwitchingRenderMethod = false;
	bool mUsingDynamicRenderingForGUI = true; //For ImGui display, to not imediately switch with the one for logic while still rendering

	//Extra padding for x64 since x64 does not align to 16 but x86 does
	#if defined(_WIN64) || defined(__x86_64__)
		#if (defined(_DEBUG))
		uint8_t padding[1]{};
		#else
			uint8_t padding[6]{}; //Contributed by RenderGraph vector member
		#endif
	#else
		#if (defined(_DEBUG))
			uint8_t padding[10]{};
		#else
			uint8_t padding[14]{}; //Contributed by RenderGraph and UniformDescriptorManager vector member
		#endif
	#endif
};