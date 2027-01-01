#pragma once

#include "Pipelines/Pipeline.hpp"
#include "Pipelines/ComputePipeline.hpp"
#include "Mesh/Drawable.hpp"
#include <unordered_map>
#include <vector>

struct PipelineDependencyInfo {
	//TODO: Expand this to depend on multiple pipelines with other types of memory barriers that are not tied to a specific pipeline
	Pipeline* dependsOnPipeline = nullptr;
	std::vector<VkBufferMemoryBarrier2> buffMemBarriers_FiF;
};

struct DrawableData {
	const Drawable* drawable;
	const Material* materialToDrawWith;
};

enum RenderNodeType
{
	GRAPHICS,
	COMPUTE
};

struct RenderNode {
public:
	static RenderNode createGraphicsNode(const Drawable* drawable, const Material* materialToDrawWith);
	static RenderNode createComputeNode(const ComputePipeline* computePipeline);

	//TODO: Potentially replace this with a callback for specific execution logic
	bool execute(VkCommandBuffer commandBuffer, VkImage& swapChainImage, VkImageView& swapChainImageView,
		uint32_t imageIndex, uint32_t currFrame, void(__stdcall* fpCmdBeginRenderingKHR)(VkCommandBuffer, const VkRenderingInfo*),
		void(__stdcall* fpCmdEndRenderingKHR)(VkCommandBuffer)) const;

	const Pipeline* getPipeline() const;
	void handleAdditionalDependencies(std::unordered_map<const Pipeline*, PipelineDependencyInfo>& depMap) const;

	bool operator==(const RenderNode& other) const;

	const Drawable* drawable;

	union {
		const Material* materialToDrawWith;
		const ComputePipeline* computePipeline;
	};

	RenderNodeType type;

private:
	uint8_t padding[4] = {};
};

class RenderGraph {
public:
	void handleAddPipelineToOrderedList(const Pipeline* pipelineToAdd);
	void addNodeToTree(const RenderNode& nodeToAdd);
	void removeDrawableDataFromTree(const RenderNode& nodeToRemove);
	void buildRenderTree(std::vector<RenderNode> activeNodes);

	void updateNodeDependencies(const RenderNode* node);
	void registerPipelineDependencies(Pipeline* pipeline);

	void handleInjectPipelineMemoryBarriers(VkCommandBuffer commandBuffer, const Pipeline* sourcePipeline,
		void(__stdcall* fpCmdPipelineBarrier2)(VkCommandBuffer, const VkDependencyInfo*));

	void addDependencyInfo(Pipeline* targetPipeline, const PipelineDependencyInfo& dependencyInfo);
	const PipelineDependencyInfo& getPipelineDependencyInfo(Pipeline* targetPipeline);

	std::vector<const Pipeline*>& getOrderedActivePipelines();
	std::unordered_map<const Pipeline*, std::vector<RenderNode>>& getRenderTree();
private:
	std::vector<const Pipeline*> mActivePipelines_Ordered;
	std::unordered_map<const Pipeline*, PipelineDependencyInfo> mDependencyMap;
	std::unordered_map<const Pipeline*, std::vector<RenderNode>> mRenderTree;
};