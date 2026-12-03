//#pragma once
#ifndef VK_COMPUTER_H
#define VK_COMPUTER_H

#include <vulkan/vulkan.h>

#include "VulkanEngine.h"

typedef RenderSystem<1> ComputerSystem;

struct Boids
{
	glm::vec3 position;
	glm::vec3 vector;
};

class VkComputer
{
public:
	VkComputer() = default;
	~VkComputer() = default;

	VkComputer(const VkComputer&) = delete;
	VkComputer& operator=(const VkComputer&) = delete;

	int Init();
	void Calculate(float dt);
	void Destroy();

	/**
	 * @brief 将boids的对象数据上传到GPU内存的缓冲区中
	 * @param array_ptr - boids对象数据的地址
	 * @param size - boids对象数据所占字节大小
	 */
	void UploadBoidsData(void* array_ptr, VkDeviceSize size);

	void WaitComputeFence(uint8_t frame_idx) const;

	// 信号同步对象
	VkSemaphore finish_boids_update_semaphores[2]{};  // 表示boids数据已更新完毕的信号
	VkFence compute_in_flight_fences[2]{};  // 等待前一帧计算的栅栏

private:

	int CreateBoidsDescriptorsetLayout();
	int CreateBoidsAlgorithmPipeline();
	int CreateBoidsUpdatePipeline();

	int CreateBoidsBufferResources();

public:
	VkDescriptorSet boids_render_set[2]{};

private:
	// boids算法描述符布局
	VkDescriptorSetLayout boids_descriptor_layout = nullptr;

	// boids算法管线布局
	VkPipelineLayout boids_algorithm_pipeline_layout = nullptr;
	// boids算法管线句柄
	VkPipeline boids_algorithm_pipeline = nullptr;
	VkDescriptorSet boids_algorithm_set[2]{};

	// boids更新管线布局
	VkPipelineLayout boids_update_pipeline_layout = nullptr;
	// boids更新管线句柄
	VkPipeline boids_update_pipeline = nullptr;
	VkDescriptorSet boids_update_set[2]{};

	VkBuffer boids_arr_buf[2]{};
	VkDeviceMemory boids_arr_buf_memory[2]{};
	VkBuffer stage_matrix_buf[2]{};
	VkDeviceMemory stage_matrix_buf_memory[2]{};

};

#endif // !VK_COMPUTER_H