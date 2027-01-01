#include "VulkanCore/RenderGraph.hpp"

RenderNode RenderNode::createGraphicsNode(const Drawable* drawable, const Material* materialToDrawWith)
{
	RenderNode newNode;
	newNode.drawable = drawable;
	newNode.materialToDrawWith = materialToDrawWith;
	newNode.type = GRAPHICS;

	return newNode;
}

RenderNode RenderNode::createComputeNode(const ComputePipeline* computePipeline)
{
	RenderNode newNode;
	newNode.computePipeline = computePipeline;
	newNode.type = COMPUTE;

	return newNode;
}

bool RenderNode::execute(VkCommandBuffer commandBuffer, VkImage& swapChainImage, VkImageView& swapChainImageView,
	uint32_t imageIndex, uint32_t currFrame, void(__stdcall* fpCmdBeginRenderingKHR)(VkCommandBuffer, const VkRenderingInfo*),
	void(__stdcall* fpCmdEndRenderingKHR)(VkCommandBuffer)) const
{
	return getPipeline()->recordPipelineCommands(commandBuffer, drawable, swapChainImage, swapChainImageView, imageIndex, currFrame, 
		fpCmdBeginRenderingKHR, fpCmdEndRenderingKHR);
}

const Pipeline* RenderNode::getPipeline() const 
{ 
	if (type == GRAPHICS)
	{
		return materialToDrawWith->pipelineForMaterial;
	}

	return computePipeline;
}

//NOTING: This would not be needed if using PVP for vertex buffers since the buffer descriptors would be looped through
void RenderNode::handleAdditionalDependencies(std::unordered_map<const Pipeline*, PipelineDependencyInfo>& depMap) const
{
	//Handles checking if drawable being added has a dependencies from another pipeline (such as the drawable rendering a buffer being 
	// written to by another active pipeline)
	if (type != GRAPHICS || drawable == nullptr) { return; }

	PipelineDependencyInfo& depInfo = depMap[materialToDrawWith->pipelineForMaterial];

	if (depInfo.dependsOnPipeline == nullptr) { return; }

	depInfo.buffMemBarriers_FiF.clear();

	//Adds memory barrier for pipelines that write to the vertex buffer of the drawable (eg. compute -> graphics)
	//TODO: Refactor so that this is not checked for all drawable vertex buffers
	for (const DescriptorSetData* descriptorSet : depInfo.dependsOnPipeline->getPipelineDescriptorSetsData())
	{
		for (const UniformBufferDescriptor& buffDescriptor : descriptorSet->getUniformBufferDescriptors())
		{
			std::vector<VkDescriptorBufferInfo> depBuffInfos = buffDescriptor.getAllBuffersInfos_FiF();
			std::vector<VkDescriptorBufferInfo> indBuffInfos = drawable->getBufferInfos_FiF();

			//If one buffer infos vector has less than the other, then it is assumed that these buffers contain imutable data
			// If they are not equal then it is assumed one of the vectors is of length 1 and the other has more than 1
			if (depBuffInfos.size() != indBuffInfos.size()) { continue; }
			if (buffDescriptor.getSourceFromPastFrame()) { continue; }

			uint32_t framesInFlight = static_cast<uint32_t>(depBuffInfos.size());
			for (uint32_t frame = 0; frame < framesInFlight; frame++)
			{
				//TODO: Reminder to potentially add a different type of synchronization if compute and graphics queues are 
				// not the same 
				if (depBuffInfos[frame].buffer == indBuffInfos[frame].buffer &&
					depBuffInfos[frame].offset == indBuffInfos[frame].offset)
				{
					VkBufferMemoryBarrier2 buffBarrier{};
					buffBarrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2;
					buffBarrier.srcStageMask = buffDescriptor.shaderStageToPipelineStage();
					buffBarrier.dstStageMask = VK_PIPELINE_STAGE_2_VERTEX_ATTRIBUTE_INPUT_BIT;
					buffBarrier.srcAccessMask = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
					buffBarrier.dstAccessMask = VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT;
					buffBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
					buffBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
					buffBarrier.buffer = depBuffInfos[frame].buffer;
					buffBarrier.size = depBuffInfos[frame].range;
					buffBarrier.offset = depBuffInfos[frame].offset;

					//Adds memory barrier data to pipeline (TODO: Since this memory barrier data is based on a specific drawable and not a 
					// whole pipeline, perhaps look into injecting memory barriers per object)
					depInfo.buffMemBarriers_FiF.push_back(buffBarrier);
				}
			}
		}
	}
}

bool RenderNode::operator==(const RenderNode& other) const
{
	if (type != other.type) return false;

	if (type == GRAPHICS)
	{
		return materialToDrawWith == other.materialToDrawWith && drawable == other.drawable;
	}

	return computePipeline == other.computePipeline;
}

void RenderGraph::handleAddPipelineToOrderedList(const Pipeline* pipelineToAdd)
{
	size_t pipelineCount = mActivePipelines_Ordered.size();
	int lastPipelineToDependOn = -1;
	int lastPipelineThatDependsOn = -1;

	//registerPipelineDependencies(pipelineToAdd);

	for (size_t i = 0; i < pipelineCount; i++)
	{
		//TODO: Add automatic detection of pipeline dependency here and setting of memory barrier for pipeline here
		if (mDependencyMap[pipelineToAdd].dependsOnPipeline == mActivePipelines_Ordered[i])
		{
			lastPipelineToDependOn = static_cast<int>(i);
		}

		if (mDependencyMap[mActivePipelines_Ordered[i]].dependsOnPipeline == pipelineToAdd)
		{
			lastPipelineThatDependsOn = static_cast<int>(i);
		}
	}

	if (lastPipelineThatDependsOn == -1)
	{
		mActivePipelines_Ordered.push_back(pipelineToAdd);
		return;
	}

	mActivePipelines_Ordered.insert(mActivePipelines_Ordered.begin() + lastPipelineThatDependsOn, pipelineToAdd);
	(void)lastPipelineToDependOn; //To be used
}

void RenderGraph::addNodeToTree(const RenderNode& nodeToAdd)
{
	if (mRenderTree.find(nodeToAdd.getPipeline()) == mRenderTree.end())
	{
		mRenderTree[nodeToAdd.getPipeline()] = {};
		handleAddPipelineToOrderedList(nodeToAdd.getPipeline());
	}

	mRenderTree[nodeToAdd.getPipeline()].push_back(nodeToAdd);
	nodeToAdd.handleAdditionalDependencies(mDependencyMap);
}

void RenderGraph::removeDrawableDataFromTree(const RenderNode& nodeToRemove)
{
	if (mRenderTree.find(nodeToRemove.getPipeline()) == mRenderTree.end())
	{
		return;
	}

	//Finds and removes mesh from render tree
	std::vector<RenderNode>* meshListForMat = &mRenderTree[nodeToRemove.getPipeline()];
	std::vector<RenderNode>::iterator element = std::find(meshListForMat->begin(), meshListForMat->end(), 
		nodeToRemove);

	if (element == meshListForMat->end()) { return; }

	meshListForMat->erase(element);

	//Removes pipeline from render graph and active pipelines list if no more materials are present that use the pipeline
	if (meshListForMat->empty())
	{
		mRenderTree.erase(nodeToRemove.getPipeline());

		std::vector<const Pipeline*>::iterator pipelineElement = std::find(mActivePipelines_Ordered.begin(),
			mActivePipelines_Ordered.end(), nodeToRemove.getPipeline());
		mActivePipelines_Ordered.erase(pipelineElement);
	}
}

void RenderGraph::buildRenderTree(std::vector<RenderNode> activeNodes)
{
	for (const RenderNode& activeDrawableData : activeNodes)
	{
		addNodeToTree(activeDrawableData);
	}
}

void RenderGraph::updateNodeDependencies(const RenderNode* node)
{
	node->handleAdditionalDependencies(mDependencyMap);
}

void RenderGraph::registerPipelineDependencies(Pipeline* pipeline)
{
	Pipeline* pipelineToDependOn = mDependencyMap[pipeline].dependsOnPipeline;

	if (pipelineToDependOn == nullptr) { return; }

	//TODO: Find more efficient way to search for dependencies
	// Iterates over all uniform buffers in each descriptor set of both pipelines to identify buffers that are 
	// shared and written to by the dependency pipeline 
	PipelineDependencyInfo& depInfo = mDependencyMap[pipeline];
	for (const DescriptorSetData* depDescriptorSet : pipelineToDependOn->getPipelineDescriptorSetsData())
	{
		for (const UniformBufferDescriptor& depBuffDescriptor : depDescriptorSet->getUniformBufferDescriptors())
		{
			for (const DescriptorSetData* descriptorSet : pipeline->getPipelineDescriptorSetsData())
			{
				for (const UniformBufferDescriptor& buffDescriptor : descriptorSet->getUniformBufferDescriptors())
				{
					std::vector<VkDescriptorBufferInfo> depBuffInfos = depBuffDescriptor.getAllBuffersInfos_FiF();
					std::vector<VkDescriptorBufferInfo> indBuffInfos = buffDescriptor.getAllBuffersInfos_FiF();

					//If one buffer infos vector has less than the other, then it is assumed that these buffers contain imutable data
					// If they are not equal then it is assumed one of the vectors is of length 1 and the other has more than 1
					if (depBuffInfos.size() != indBuffInfos.size()) { continue; }

					uint32_t framesInFlight = static_cast<uint32_t>(depBuffInfos.size());
					for (uint32_t frame = 0; frame < framesInFlight; frame++)
					{
						if (depBuffInfos[frame].buffer == indBuffInfos[frame].buffer &&
							depBuffInfos[frame].offset == indBuffInfos[frame].offset)
						{
							VkBufferMemoryBarrier2 buffBarrier{};
							buffBarrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2;
							buffBarrier.srcStageMask = depBuffDescriptor.shaderStageToPipelineStage();
							buffBarrier.dstStageMask = buffDescriptor.shaderStageToPipelineStage();
							buffBarrier.srcAccessMask = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
							buffBarrier.dstAccessMask = VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT;
							buffBarrier.buffer = depBuffInfos[frame].buffer;
							buffBarrier.size = depBuffInfos[frame].range;
							buffBarrier.offset = depBuffInfos[frame].offset;

							//Adds memory barrier
							depInfo.buffMemBarriers_FiF.push_back(buffBarrier);
						}
					}
				}
			}
		}
	}
}

void RenderGraph::handleInjectPipelineMemoryBarriers(VkCommandBuffer commandBuffer, const Pipeline* sourcePipeline,
	void(__stdcall* fpCmdPipelineBarrier2)(VkCommandBuffer, const VkDependencyInfo*))
{
	const PipelineDependencyInfo& depInfo = mDependencyMap[sourcePipeline];
	if (depInfo.dependsOnPipeline != nullptr)
	{
		VkDependencyInfo dependencyInfo{};
		dependencyInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
		dependencyInfo.bufferMemoryBarrierCount = static_cast<uint32_t>(depInfo.buffMemBarriers_FiF.size());
		dependencyInfo.pBufferMemoryBarriers = depInfo.buffMemBarriers_FiF.data();

		fpCmdPipelineBarrier2(commandBuffer, &dependencyInfo);
	}
}

void RenderGraph::addDependencyInfo(Pipeline* targetPipeline, const PipelineDependencyInfo& dependencyInfo)
{
	mDependencyMap[targetPipeline] = dependencyInfo;
}

const PipelineDependencyInfo& RenderGraph::getPipelineDependencyInfo(Pipeline* targetPipeline)
{
	return mDependencyMap[targetPipeline];
}

//Inline one liners
std::vector<const Pipeline*>& RenderGraph::getOrderedActivePipelines() { return mActivePipelines_Ordered; }
std::unordered_map<const Pipeline*, std::vector<RenderNode>>& RenderGraph::getRenderTree() { return mRenderTree; }
