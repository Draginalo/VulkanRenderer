#include "VulkanCore/RenderGraph.hpp"

void RenderGraph::handleAddPipelineToOrderedList(Pipeline* pipelineToAdd)
{
	size_t pipelineCount = mActivePipelines_Ordered.size();
	int lastPipelineToDependOn = -1;
	int lastPipelineThatDependsOn = -1;

	//handleRegisterPipelineDependencyData(pipelineToAdd);

	for (size_t i = 0; i < pipelineCount; i++)
	{
		//TODO: Add automatic detection of pipeline dependency here and setting of memory barrier for pipeline here
		if (pipelineToAdd->getPipelineDependencyInfo()->dependsOnPipeline == mActivePipelines_Ordered[i])
		{
			lastPipelineToDependOn = static_cast<int>(i);
		}

		if (mActivePipelines_Ordered[i]->getPipelineDependencyInfo()->dependsOnPipeline == pipelineToAdd)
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

void RenderGraph::addDrawableToRenderTree(DrawableData drawableDataToAdd)
{
	if (mRenderTree.find(drawableDataToAdd.materialToDrawWith->pipelineForMaterial) == mRenderTree.end())
	{
		mRenderTree[drawableDataToAdd.materialToDrawWith->pipelineForMaterial] = {};
		handleAddPipelineToOrderedList(drawableDataToAdd.materialToDrawWith->pipelineForMaterial);
	}

	mRenderTree[drawableDataToAdd.materialToDrawWith->pipelineForMaterial].push_back(drawableDataToAdd.drawable);
	handleRegisterDrawableDependencyData(drawableDataToAdd);
}

void RenderGraph::removeDrawableFromRenderTree(const DrawableData drawableDataToRemove)
{
	if (mRenderTree.find(drawableDataToRemove.materialToDrawWith->pipelineForMaterial) == mRenderTree.end())
	{
		return;
	}

	//Finds and removes mesh from render tree
	std::vector<const Drawable*>* meshListForMat = &mRenderTree[drawableDataToRemove.materialToDrawWith->pipelineForMaterial];
	std::vector<const Drawable*>::iterator element = std::find(meshListForMat->begin(), meshListForMat->end(), 
		drawableDataToRemove.drawable);

	if (element == meshListForMat->end()) { return; }

	meshListForMat->erase(element);

	//Removes pipeline from render graph and active pipelines list if no more materials are present that use the pipeline
	if (meshListForMat->empty())
	{
		mRenderTree.erase(drawableDataToRemove.materialToDrawWith->pipelineForMaterial);

		std::vector<Pipeline*>::iterator pipelineElement = std::find(mActivePipelines_Ordered.begin(),
			mActivePipelines_Ordered.end(), drawableDataToRemove.materialToDrawWith->pipelineForMaterial);
		mActivePipelines_Ordered.erase(pipelineElement);
	}
}

void RenderGraph::buildRenderTree(std::vector<DrawableData> activeDrawablesData)
{
	for (const DrawableData& activeDrawableData : activeDrawablesData)
	{
		addDrawableToRenderTree(activeDrawableData);
	}
}

void RenderGraph::handleRegisterDrawableDependencyData(DrawableData drawableData)
{
	//Handles checking if drawable being added has a dependencies from another pipeline (such as the drawable rendering a buffer being 
	// written to by another active pipeline)
	if (drawableData.drawable == nullptr) { return; }

	PipelineDependencyInfo* depInfo = drawableData.materialToDrawWith->pipelineForMaterial->getPipelineDependencyInfo();

	if (depInfo->dependsOnPipeline == nullptr) { return; }

	depInfo->buffMemBarriers.clear();

	//Adds memory barrier for pipelines that write to the vertex buffer of the drawable (eg. compute -> graphics)
	//TODO: Refactor so that this is not checked for all drawable vertex buffers
	for (const DescriptorSetData* descriptorSet : depInfo->dependsOnPipeline->getPipelineDescriptorSetsData())
	{
		for (const UniformBufferDescriptor& buffDescriptor : descriptorSet->getUniformBufferDescriptors())
		{
			std::vector<VkDescriptorBufferInfo> depBuffInfos = buffDescriptor.getAllBuffersInfos_FiF();
			std::vector<VkDescriptorBufferInfo> indBuffInfos = drawableData.drawable->getBufferInfos_FiF();

			//If one buffer infos vector has less than the other, then it is assumed that these buffers contain imutable data
			// If they are not equal then it is assumed one of the vectors is of length 1 and the other has more than 1
			if (depBuffInfos.size() != indBuffInfos.size()) { continue; }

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
					depInfo->buffMemBarriers.push_back(buffBarrier);
				}
			}
		}
	}
}

void RenderGraph::handleRegisterPipelineDependencyData(Pipeline* pipeline)
{
	Pipeline* pipelineToDependOn = pipeline->getPipelineDependencyInfo()->dependsOnPipeline;

	if (pipelineToDependOn == nullptr) { return; }

	//TODO: Find more efficient way to search for dependencies
	// Iterates over all uniform buffers in each descriptor set of both pipelines to identify buffers that are 
	// shared and written to by the dependency pipeline 
	PipelineDependencyInfo* depInfo = pipeline->getPipelineDependencyInfo();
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
							depInfo->buffMemBarriers.push_back(buffBarrier);
						}
					}
				}
			}
		}
	}
}

//Inline one liners
std::vector<Pipeline*>* RenderGraph::getOrderedActivePipelines() { return &mActivePipelines_Ordered; }
std::unordered_map<Pipeline*, std::vector<const Drawable*>>& RenderGraph::getRenderTree()
{ return mRenderTree; }
