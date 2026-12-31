#pragma once

#include "Pipelines/Pipeline.hpp"
#include "Mesh/Drawable.hpp"
#include <unordered_map>
#include <vector>

struct RenderNode {
	const Drawable* drawable;
	const Material* materialToDrawWith;
};

class RenderGraph {
public:
	void handleAddPipelineToOrderedList(Pipeline* pipelineToAdd);
	void addRenderNodeToTree(RenderNode drawableDataToAdd);
	void removeRenderNodeFromTree(const RenderNode drawableDataToRemove);
	void buildRenderTree(std::vector<RenderNode> activeDrawablesData);

	void registerRenderNodeDependencies(RenderNode drawableData);
	void registerPipelineDependencies(Pipeline* pipeline);

	std::vector<Pipeline*>* getOrderedActivePipelines();
	std::unordered_map<Pipeline*, std::vector<const Drawable*>>&
		getRenderTree();
private:
	std::vector<Pipeline*> mActivePipelines_Ordered;
	std::unordered_map<Pipeline*, std::vector<const Drawable*>> mRenderTree;
};