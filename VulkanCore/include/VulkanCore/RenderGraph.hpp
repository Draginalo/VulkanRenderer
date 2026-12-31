#pragma once

#include "Pipelines/Pipeline.hpp"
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

struct RenderNode {
	virtual const Pipeline* getPipeline() const = 0;
	virtual ~RenderNode() = default;
};

struct DrawableNode : RenderNode {
	const Drawable* drawable;
	const Material* materialToDrawWith;

	const Pipeline* getPipeline() const override;
};

struct ComputeNode : RenderNode {
	const Pipeline* pipeline;

	const Pipeline* getPipeline() const override;
};

class RenderGraph {
public:
	void handleAddPipelineToOrderedList(Pipeline* pipelineToAdd);
	void addDrawableDataToTree(DrawableData drawableDataToAdd);
	void removeDrawableDataFromTree(const DrawableData drawableDataToRemove);
	void buildRenderTree(std::vector<DrawableData> activeDrawablesData);

	void registerDrawableDataDependencies(DrawableData drawableData);
	void registerPipelineDependencies(Pipeline* pipeline);

	void handleInjectPipelineMemoryBarriers(VkCommandBuffer commandBuffer, Pipeline* sourcePipeline,
		void(__stdcall* fpCmdPipelineBarrier2)(VkCommandBuffer, const VkDependencyInfo*));

	void addDependencyInfo(Pipeline* targetPipeline, const PipelineDependencyInfo& dependencyInfo);
	const PipelineDependencyInfo& getPipelineDependencyInfo(Pipeline* targetPipeline);

	std::vector<Pipeline*>* getOrderedActivePipelines();
	std::unordered_map<Pipeline*, std::vector<const Drawable*>>&
		getRenderTree();
private:
	std::vector<Pipeline*> mActivePipelines_Ordered;
	std::unordered_map<Pipeline*, PipelineDependencyInfo> mDependencyMap;
	std::unordered_map<Pipeline*, std::vector<const Drawable*>> mRenderTree;
};