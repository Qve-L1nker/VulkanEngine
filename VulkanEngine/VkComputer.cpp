#include <vulkan/vulkan.h>
#include <SDL3/SDL.h>

#include "VkComputer.h"
#include "Log_about.h"
#include "GlobalObject.h"

int VkComputer::Init()
{
	if (CreateBoidsDescriptorsetLayout()) { return 1; }
	if (CreateBoidsAlgorithmPipeline()) { return 1; }
	if (CreateBoidsUpdatePipeline()) { return 1; }
	if (CreateBoidsBufferResources()) { return 1; }

	VkSemaphoreCreateInfo semaphore_info{};
	semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
	VkFenceCreateInfo fenceInfo{};
	fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	fenceInfo.flags = 0;//VK_FENCE_CREATE_SIGNALED_BIT;
	VkResult result;

	for (int i = 0; i < 2; i++)
	{
		result = vkCreateSemaphore(GlobalVkEngine().device, &semaphore_info, nullptr, &finish_boids_update_semaphores[i]);
		if (result != VK_SUCCESS)
		{
			SDL_Log(LOG_ERROR("Failed to Create Boid Update Finish Semaphore!([%d], Error: %d)"), i, result);
			return 1;
		}

		result = vkCreateFence(GlobalVkEngine().device, &fenceInfo, nullptr, &compute_in_flight_fences[i]);
		if (result != VK_SUCCESS)
		{
			SDL_Log(LOG_ERROR("Failed to Create compute in flight fence!([%d], Error: %d)"), i, result);
			return 1;
		}
	}

	SDL_Log(LOG_SUCCESS("Successfully created Boid Update Finish Semaphore and compute fench!"));

	return 0;
}

void VkComputer::Calculate(float dt)
{
	const VulkanEngine& vk_engine = GlobalVkEngine();
	uint8_t cur_frame_idx = vk_engine.current_frame;
	VkCommandBuffer cmd_buf = vk_engine.cmd_bufs[cur_frame_idx];
	float delta_t = dt;
	VkResult result;

	// 等待前一帧的计算
	vk_engine.WaitPrevFrame(cur_frame_idx);

	// 重置命令缓冲区
	vkResetCommandBuffer(cmd_buf, 0);

	// 开始命令记录
	VkCommandBufferBeginInfo buf_begin_info{};
	buf_begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	buf_begin_info.flags = 0;
	buf_begin_info.pInheritanceInfo = nullptr;
	result = vkBeginCommandBuffer(cmd_buf, &buf_begin_info);
	if (result != VK_SUCCESS)
	{
		SDL_Log(LOG_ERROR("Failed to Begin recording Compute Command!(Error: %d)"), result);
	}

	// algorithm
	vkCmdBindPipeline(cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, boids_algorithm_pipeline);
	vkCmdBindDescriptorSets(cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, boids_algorithm_pipeline_layout, 0, 1, &boids_algorithm_set[cur_frame_idx], 0, nullptr);
	vkCmdDispatch(cmd_buf, 400, 400, 1);
	// update
	vkCmdBindPipeline(cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, boids_update_pipeline);
	vkCmdBindDescriptorSets(cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, boids_update_pipeline_layout, 0, 1, &boids_update_set[cur_frame_idx], 0, nullptr);
	vkCmdPushConstants(cmd_buf, boids_update_pipeline_layout,
		VK_SHADER_STAGE_COMPUTE_BIT,
		0, sizeof(float),
		&delta_t
	);
	vkCmdDispatch(cmd_buf, 400, 1, 1);

	result = vkEndCommandBuffer(cmd_buf);
	if (result != VK_SUCCESS)
	{
		SDL_Log(LOG_ERROR("Failed to recording Command Buffer!(Error: %d)"), result);
	}

	// 提交命令
	VkSubmitInfo submit_info{};
	// VkSemaphore wait_semaphores[] = { vk_engine.render_finished_semaphores[cur_frame_idx] };
	// VkPipelineStageFlags wait_stages[] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
	VkSemaphore signal_semaphore[] = { finish_boids_update_semaphores[cur_frame_idx] };

	submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submit_info.waitSemaphoreCount = 0;
	submit_info.pWaitSemaphores = nullptr;
	submit_info.pWaitDstStageMask = nullptr;
	submit_info.commandBufferCount = 1;
	submit_info.pCommandBuffers = &cmd_buf;
	submit_info.signalSemaphoreCount = 1;
	submit_info.pSignalSemaphores = signal_semaphore;

	result = vkQueueSubmit(vk_engine.computerqueue, 1, &submit_info, compute_in_flight_fences[cur_frame_idx]);
	if (result != VK_SUCCESS)
	{
		SDL_Log(LOG_ERROR("Failed to Submit Draw Command!(Error: %d)"), result);
	}
}

void VkComputer::Destroy()
{
	VkDevice device = GlobalVkEngine().device;

	for (uint32_t i = 0; i < 2; i++)
	{
		vkDestroySemaphore(device, finish_boids_update_semaphores[i], nullptr);
		vkDestroyFence(device, compute_in_flight_fences[i], nullptr);
		GlobalVkEngine().DestroyBuffer(stage_matrix_buf[i], stage_matrix_buf_memory[i]);
		GlobalVkEngine().DestroyBuffer(boids_arr_buf[i], boids_arr_buf_memory[i]);
	}
	vkDestroyPipeline(device, boids_update_pipeline, nullptr);
	vkDestroyPipeline(device, boids_algorithm_pipeline, nullptr);
	vkDestroyPipelineLayout(device, boids_update_pipeline_layout, nullptr);
	vkDestroyPipelineLayout(device, boids_algorithm_pipeline_layout, nullptr);
	vkDestroyDescriptorSetLayout(device, boids_descriptor_layout, nullptr);
}

void VkComputer::UploadBoidsData(void* array_ptr, VkDeviceSize size)
{
	const VulkanEngine& vk_engine = GlobalVkEngine();
	VkDevice device = vk_engine.device;

	// 创建一个暂存缓冲区
	VkBuffer staging_buf;
	VkDeviceMemory staging_buf_mem;
	if (vk_engine.CreateBuffer(size,
		VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
		&staging_buf, &staging_buf_mem))
	{
		SDL_Log(LOG_ERROR("Failed to create staging buffer!"));
	}

	// 将顶点数据映射到暂存缓冲区中
	void* data;
	vkMapMemory(device, staging_buf_mem, 0, size, 0, &data);
	memcpy(data, array_ptr, (size_t)size);
	vkUnmapMemory(device, staging_buf_mem);


	// 开始记录单次命令
	//VkCommandBufferAllocateInfo alloc_info{};
	VkCommandBuffer staging_cmd_buf;

	// 创建一个临时命令缓冲区，用于提交缓冲区复制的命令
	/*alloc_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	alloc_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	alloc_info.commandPool = vk_engine.cmd_pool;
	alloc_info.commandBufferCount = 1;
	vkAllocateCommandBuffers(device, &alloc_info, &staging_cmd_buf);

	VkCommandBufferBeginInfo begin_info{};
	begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	begin_info.flags = 0;
	vkBeginCommandBuffer(staging_cmd_buf, &begin_info);*/
	staging_cmd_buf = vk_engine.BeginSingleTimeCommands();

	VkBufferCopy copy_region[1]{};
	copy_region[0].srcOffset = 0;
	copy_region[0].dstOffset = 0;
	copy_region[0].size = size;
	vkCmdCopyBuffer(staging_cmd_buf, staging_buf, boids_arr_buf[0], 1, copy_region);
	vkCmdCopyBuffer(staging_cmd_buf, staging_buf, boids_arr_buf[1], 1, copy_region);

	// 结束记录并提交
	vk_engine.EndAndSubmitSingleTimeCommands(vk_engine.graphicsqueue, staging_cmd_buf);

	// 释放和销毁暂存缓冲区
	vkDestroyBuffer(device, staging_buf, nullptr);
	vkFreeMemory(device, staging_buf_mem, nullptr);
}

void VkComputer::WaitComputeFence(uint8_t frame_idx) const
{
	vkWaitForFences(GlobalVkEngine().device, 1, &compute_in_flight_fences[frame_idx], VK_TRUE, UINT64_MAX);
	vkResetFences(GlobalVkEngine().device, 1, &compute_in_flight_fences[frame_idx]);
}

int VkComputer::CreateBoidsDescriptorsetLayout()
{
	VkResult result;

	//// descriptor set layout
	VkDescriptorSetLayoutBinding bindings[2]{};
	bindings[0].binding = 0;
	bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
	bindings[0].descriptorCount = 1;
	bindings[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_VERTEX_BIT;
	bindings[0].pImmutableSamplers = nullptr;
	bindings[1].binding = 1;
	bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
	bindings[1].descriptorCount = 1;
	bindings[1].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
	bindings[1].pImmutableSamplers = nullptr;

	VkDescriptorSetLayoutCreateInfo layoutInfo{};
	layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
	layoutInfo.bindingCount = 2;
	layoutInfo.pBindings = bindings;

	result = vkCreateDescriptorSetLayout(GlobalVkEngine().device, &layoutInfo, nullptr, &boids_descriptor_layout);
	if (result != VK_SUCCESS) {
		SDL_Log(LOG_ERROR("Failed to create compute descriptor set layout!(Error code: %d)"), result);
		return 1;
	}
	SDL_Log(LOG_SUCCESS("Successfully created boids compute descriptor set layout!"));

	return 0;
}

int VkComputer::CreateBoidsAlgorithmPipeline()
{
	VkResult result;

	//// pipeline layout
	VkDescriptorSetLayout des_layouts[] = { boids_descriptor_layout };
	VkPipelineLayoutCreateInfo layout_info{};
	layout_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	layout_info.setLayoutCount = 1;
	layout_info.pSetLayouts = des_layouts;
	layout_info.pushConstantRangeCount = 0;
	layout_info.pPushConstantRanges = nullptr;

	result = vkCreatePipelineLayout(GlobalVkEngine().device, &layout_info, nullptr, &boids_algorithm_pipeline_layout);
	if (result != VK_SUCCESS)
	{
		SDL_Log(LOG_ERROR("Failed to create boids algorithm compute pipeline layout!(Error code: %d)"), result);
		return 1;
	}
	SDL_Log(LOG_SUCCESS("Successfully created boids algorithm compute pipeline layout!"));


	//// computer pipeline
	VkShaderModule comp_shader_module;
	if (GlobalVkEngine().CreateShaderModule("shaders/boids_algorithm_computer_shader.comp.spv", &comp_shader_module)) { return 1; }


	VkPipelineShaderStageCreateInfo computeShaderStageInfo{};
	computeShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	computeShaderStageInfo.stage = VK_SHADER_STAGE_COMPUTE_BIT;
	computeShaderStageInfo.module = comp_shader_module;
	computeShaderStageInfo.pName = "main";

	VkComputePipelineCreateInfo create_info{};
	create_info.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
	create_info.layout = boids_algorithm_pipeline_layout;
	create_info.stage = computeShaderStageInfo;

	result = vkCreateComputePipelines(GlobalVkEngine().device, nullptr, 1, &create_info, nullptr, &boids_algorithm_pipeline);
	if (result != VK_SUCCESS)
	{
		SDL_Log(LOG_ERROR("Failed to create boids algorithm compute pipeline!(Error code: %d)"), result);
		return 1;
	}
	SDL_Log(LOG_SUCCESS("Successfully created boids algorithm compute pipeline!"));

	// 销毁着色器模块
	vkDestroyShaderModule(GlobalVkEngine().device, comp_shader_module, nullptr);

	return 0;
}

int VkComputer::CreateBoidsUpdatePipeline()
{
	VkResult result;

	//// pipeline layout
	VkPushConstantRange push_constant_range[1]{};
	push_constant_range[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
	push_constant_range[0].offset = 0;
	push_constant_range[0].size = sizeof(float);
	VkDescriptorSetLayout des_layouts[] = { boids_descriptor_layout };
	VkPipelineLayoutCreateInfo layout_info{};
	layout_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	layout_info.setLayoutCount = 1;
	layout_info.pSetLayouts = des_layouts;
	layout_info.pushConstantRangeCount = 1;
	layout_info.pPushConstantRanges = push_constant_range;

	result = vkCreatePipelineLayout(GlobalVkEngine().device, &layout_info, nullptr, &boids_update_pipeline_layout);
	if (result != VK_SUCCESS)
	{
		SDL_Log(LOG_ERROR("Failed to create boids update compute pipeline layout!(Error code: %d)"), result);
		return 1;
	}
	SDL_Log(LOG_SUCCESS("Successfully created boids update compute pipeline layout!"));


	//// computer pipeline
	VkShaderModule comp_shader_module;
	if (GlobalVkEngine().CreateShaderModule("shaders/boids_update_computer_shader.comp.spv", &comp_shader_module)) { return 1; }


	VkPipelineShaderStageCreateInfo computeShaderStageInfo{};
	computeShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	computeShaderStageInfo.stage = VK_SHADER_STAGE_COMPUTE_BIT;
	computeShaderStageInfo.module = comp_shader_module;
	computeShaderStageInfo.pName = "main";

	VkComputePipelineCreateInfo create_info{};
	create_info.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
	create_info.layout = boids_update_pipeline_layout;
	create_info.stage = computeShaderStageInfo;

	result = vkCreateComputePipelines(GlobalVkEngine().device, nullptr, 1, &create_info, nullptr, &boids_update_pipeline);
	if (result != VK_SUCCESS)
	{
		SDL_Log(LOG_ERROR("Failed to create boids update compute pipeline!(Error code: %d)"), result);
		return 1;
	}
	SDL_Log(LOG_SUCCESS("Successfully created boids update compute pipeline!"));

	// 销毁着色器模块
	vkDestroyShaderModule(GlobalVkEngine().device, comp_shader_module, nullptr);

	return 0;
}

int VkComputer::CreateBoidsBufferResources()
{
	const VulkanEngine& vk_engine = GlobalVkEngine();

	const VkDeviceSize array_size = 400 * sizeof(Boids);
	const VkDeviceSize matrix_size = 400 * 400 * sizeof(Boids);

	for (uint32_t i=0; i < 2; i++)
	{
		// boids array
		if (vk_engine.CreateBuffer(array_size,
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
			VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
			&boids_arr_buf[i], &boids_arr_buf_memory[i]))
		{
			SDL_Log(LOG_ERROR("Failed to create boids object array buffer!"));
			return 1;
		}
		// stage matrix
		if (vk_engine.CreateBuffer(matrix_size,
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
			VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
			&stage_matrix_buf[i], &stage_matrix_buf_memory[i]))
		{
			SDL_Log(LOG_ERROR("Failed to create stage matrix buffer!"));
			return 1;
		}

		//// 创建描述符集
		vk_engine.CreateDescriptorSets(boids_descriptor_layout, vk_engine.descriptor_pool, &boids_algorithm_set[i]);
		vk_engine.CreateDescriptorSets(boids_descriptor_layout, vk_engine.descriptor_pool, &boids_update_set[i]);
		vk_engine.CreateDescriptorSets(GlobalVkRenderer().GetGeneral3DModelRenderSystem().descriptor_layout[3], vk_engine.descriptor_pool, &boids_render_set[i]);

		VkDescriptorBufferInfo buf_info[2]{};
		buf_info[0].buffer = boids_arr_buf[i];
		buf_info[0].offset = 0;
		buf_info[0].range = array_size;
		buf_info[1].buffer = stage_matrix_buf[i];
		buf_info[1].offset = 0;
		buf_info[1].range = matrix_size;

		VkWriteDescriptorSet descriptor_writes[5]{};
		descriptor_writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		descriptor_writes[0].dstSet = boids_algorithm_set[i];
		descriptor_writes[0].dstBinding = 0;
		descriptor_writes[0].dstArrayElement = 0;
		descriptor_writes[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
		descriptor_writes[0].descriptorCount = 1;
		descriptor_writes[0].pBufferInfo = &buf_info[0];
		descriptor_writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		descriptor_writes[1].dstSet = boids_algorithm_set[i];
		descriptor_writes[1].dstBinding = 1;
		descriptor_writes[1].dstArrayElement = 0;
		descriptor_writes[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
		descriptor_writes[1].descriptorCount = 1;
		descriptor_writes[1].pBufferInfo = &buf_info[1];

		descriptor_writes[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		descriptor_writes[2].dstSet = boids_update_set[i];
		descriptor_writes[2].dstBinding = 0;
		descriptor_writes[2].dstArrayElement = 0;
		descriptor_writes[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
		descriptor_writes[2].descriptorCount = 1;
		descriptor_writes[2].pBufferInfo = &buf_info[1];
		descriptor_writes[3].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		descriptor_writes[3].dstSet = boids_update_set[i];
		descriptor_writes[3].dstBinding = 1;
		descriptor_writes[3].dstArrayElement = 0;
		descriptor_writes[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
		descriptor_writes[3].descriptorCount = 1;
		descriptor_writes[3].pBufferInfo = &buf_info[0];

		descriptor_writes[4].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		descriptor_writes[4].dstSet = boids_render_set[i];
		descriptor_writes[4].dstBinding = 0;
		descriptor_writes[4].dstArrayElement = 0;
		descriptor_writes[4].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
		descriptor_writes[4].descriptorCount = 1;
		descriptor_writes[4].pBufferInfo = &buf_info[0];

		vkUpdateDescriptorSets(vk_engine.device, 5, descriptor_writes, 0, nullptr);
	}


	return 0;
}
