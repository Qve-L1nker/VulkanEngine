//#pragma once
#ifndef _GLOBAL_OBJECT_H
#define _GLOBAL_OBJECT_H

#include "ResourcesManager.h"
#include "VulkanEngine.h"
#include "VkRenderer.h"
#include "VkComputer.h"

/*
 * 所有的全局变量的声明
**/

// 全局资源管理器
extern ResourcesManager Global_resources_manager;
// 全局Vulkan实例
extern VulkanEngine Global_vk_engine;
// 全局渲染器
extern VkRenderer Global_vk_renderer;
// 全局vulkan计算器
extern VkComputer Global_vk_computer;

inline const ResourcesManager& GlobalResourcesManager()
{
	return Global_resources_manager;
}

inline const VulkanEngine& GlobalVkEngine()
{
	return Global_vk_engine;
}

inline const VkRenderer& GlobalVkRenderer()
{
	return Global_vk_renderer;
}

inline const VkComputer& GlobalVkComputer()
{
	return Global_vk_computer;
}

#endif // !_GLOBAL_OBJECT_H
