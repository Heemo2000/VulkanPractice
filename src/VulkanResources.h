#pragma once
#include <volk.h>
#include <vk_mem_alloc.h>

#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

struct RenderItem
{
	glm::mat4 WVP;
	glm::mat4 WorldMatrix;
	uint32_t MaterialIndex = 0;
};



struct GPUImage
{
	VkImage Image;
	VkImageView View;
	VmaAllocation Allocation = nullptr;
};

struct GPUBuffer
{
	VkBuffer Buffer = VK_NULL_HANDLE;
	uint64_t DeviceAddress = 0;
	VmaAllocation Allocation = nullptr;
};



struct FrameResources
{
	VkCommandPool CommandPool = VK_NULL_HANDLE;
	VkCommandBuffer CommandBuffer = VK_NULL_HANDLE;
	VkSemaphore ImageAcquiredSemaphore = VK_NULL_HANDLE;
	VkDescriptorSet DescriptorSet = VK_NULL_HANDLE;
	GPUBuffer IndirectDrawBuffer;
	GPUBuffer RenderItemBuffer;
	GPUBuffer LightBuffer;
	VkDrawIndexedIndirectCommand* IndirectDrawPtr = nullptr;
	RenderItem* RenderItemPtr = nullptr;
};

struct FrameConstants
{

	uint64_t VertexBufferAddress = 0;
	uint64_t MaterialBufferAddress = 0;
	uint64_t RenderItemsAddress = 0;
	uint64_t LightBufferAddress = 0;
	glm::vec3 CamPosition;
	uint32_t NumDirLights = 0;
	uint32_t NumPointLights = 0;
	uint32_t NumSpotLights = 0;
};