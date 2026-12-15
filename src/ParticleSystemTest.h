#pragma once
#define VK_NO_PROTOTYPES
#include <SDL3/SDL_vulkan.h>

#include <volk.h>
#include <vk_mem_alloc.h>
#include <shaderc/shaderc.hpp>

#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>


#include<string>
#include<vector>
#include<array>
#include<utility>
#include "Resources.h"
#include "NodeWorld.h"
#include "Light.h"
#include "Camera.h"
#include "VulkanResources.h"
#include "particle_system_management/ParticleSystem.h"
#include "particle_system_management/ParticleResources.h"
#include <filesystem>
#include <tinygltf/tiny_gltf_v3.h>



struct ParticleSystemFrameResources
{
	VkCommandPool CommandPool = VK_NULL_HANDLE;
	VkCommandBuffer CommandBuffer = VK_NULL_HANDLE;
	VkSemaphore ImageAcquiredSemaphore = VK_NULL_HANDLE;
	VkDescriptorSet DescriptorSet = VK_NULL_HANDLE;
	
	GPUBuffer VertexBuffer;
	GPUBuffer IndexBuffer;
	GPUBuffer IndirectDrawBuffer;
	GPUBuffer RenderItemBuffer;
	GPUBuffer LightBuffer;
	GPUBuffer MaterialBuffer;
	
	VkDrawIndexedIndirectCommand* IndirectDrawPtr = nullptr;
	RenderItem* RenderItemPtr = nullptr;
};

struct ParticleSystemFrameConstants
{
	uint64_t VertexBufferAddress = 0;
	uint64_t RenderItemsAddress = 0;
	uint64_t MaterialBufferAddress = 0;
	uint64_t LightBufferAddress = 0;

	glm::vec3 CamPosition = glm::vec3(0.0f, 0.0f, 0.0f);
	
	uint32_t NumDirLights = 0;
	uint32_t NumPointLights = 0;
	uint32_t NumSpotLights = 0;
};


class ParticleSystemTest
{
	constexpr static uint32_t VulkanVersion = VK_API_VERSION_1_4;
	constexpr static VkFormat ExpectedSwapchainFormat = VK_FORMAT_B8G8R8A8_SRGB;
	constexpr static VkFormat DepthFormat = VK_FORMAT_D32_SFLOAT;
	constexpr static uint32_t MaxFramesInFlight = 3;
	constexpr static size_t MaxTextures = 10;
	constexpr static size_t MaxLights = 8;
	constexpr static size_t MaxParticles = 100;
	

public:
	ParticleSystemTest() = delete;
	ParticleSystemTest(const ParticleSystemTest& instance) = delete;
	ParticleSystemTest(const ParticleSystemTest&& instance) = delete;
	ParticleSystemTest(uint32_t width, uint32_t height);

public:
	bool Initialize();
	void Run();
	void Shutdown();

private:
	static VkBool32 DebugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
		VkDebugUtilsMessageTypeFlagsEXT messageType,
		const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
		void* pUserData);

private:
	void Render();

private:
	void DestroySwapchain();
private:
	bool CreateWindow();
	bool CreateInstance();
	bool CreateSurface();
	VkPhysicalDevice FindPhysicalDevice();
	bool FindGraphicsQueueIndex();
	bool CreateLogicalDevice(VkPhysicalDevice physicalDevice);
	bool InitializeVMA();
	bool CreateSwapchain(uint32_t width, uint32_t height);
	bool CreateShaders();
	bool CreateDescriptorSets();
	VkShaderModule CreateShaderModule(const std::string& fileName, shaderc_shader_kind kind) const;
	VkPipeline CreateGraphicsPipeline();
	bool CreateSyncResources();
	bool CreateCommandBuffers();
	bool CreateCommonResources();
	bool CreateVertexAndIndexBuffers();
	bool CreateIndirectDrawBuffers();
	bool CreateResourceBuffers();
	bool CreateMaterialBuffers();

	VkCommandBuffer StartTransientCommandBuffer();
	std::pair<uint32_t, GPUBuffer> CreateImage(VkCommandBuffer commandBuffer, const Image& image);
	void SubmitTransientCommandBuffer(VkCommandBuffer commandBuffer);

	GPUBuffer CreateBuffer(VkBufferUsageFlags usage, size_t byteSize, bool mappable, VmaMemoryUsage memoryUsage);
	void MapCopyBufferData(const GPUBuffer& buffer, size_t bufferOffset, void* data, size_t byteSize);

	void UpdateTextureDescriptors();
private:
	uint32_t m_Width;
	uint32_t m_Height;
	SDL_Window* m_Window;
	bool m_Running = false;

private:
	VkInstance m_Instance = VK_NULL_HANDLE;
	VkSurfaceKHR m_Surface = VK_NULL_HANDLE;
	VkPhysicalDevice m_PhysicalDevice = VK_NULL_HANDLE;
	uint32_t m_GraphicsQueueIndex = -1;
	VkDevice m_LogicalDevice = VK_NULL_HANDLE;
	VkQueue m_GraphicsQueue = VK_NULL_HANDLE;
	VmaAllocator m_Allocator = nullptr;

	VkSwapchainKHR m_Swapchain = VK_NULL_HANDLE;
	std::vector<VkImage> m_SwapchainImages;
	std::vector<VkImageView> m_SwapchainImageViews;
	std::vector<VkSemaphore> m_RenderCompleteSemaphores;
	bool m_RequireSwapchainRecreate = false;
	uint32_t m_SwapchainWidth = 0;
	uint32_t m_SwapchainHeight = 0;
	VkFormat m_RequiredSwapchainFormat = VK_FORMAT_UNDEFINED;

	VkImage m_DepthImage = VK_NULL_HANDLE;
	VmaAllocation m_DepthImageAllocation = nullptr;
	VkImageView m_DepthImageView = VK_NULL_HANDLE;

	VkShaderModule m_VertexShader = VK_NULL_HANDLE;
	VkShaderModule m_FragmentShader = VK_NULL_HANDLE;

	VkPipelineLayout m_PipelineLayout = VK_NULL_HANDLE;
	VkPipeline m_Pipeline = VK_NULL_HANDLE;

	VkSemaphore m_TimelineSemaphore = VK_NULL_HANDLE;
	VkCommandPool m_TransientCommandPool = VK_NULL_HANDLE;
	std::array<ParticleSystemFrameResources, MaxFramesInFlight> m_FrameResources;

	uint32_t m_FrameIndex = 0;
	uint64_t m_NextSignalValue = MaxFramesInFlight + 1;

	std::vector<Vertex> m_Vertices;
	std::vector<uint32_t> m_Indices;
	
	std::vector<GPUImage> m_Images;
	std::vector<Material> m_Materials;
	std::vector<Texture> m_Textures;
	std::vector<VkSampler> m_Samplers;

	size_t m_VertOffset = 0;
	size_t m_IndexOffset = 0;
	uint32_t m_PSDefaultImageID = 0;
	uint32_t m_PSDefaultMaterialID = 0;
	
	VkDescriptorPool m_DescPool;
	VkDescriptorSet m_GlobalDescSet;
	VkDescriptorSetLayout m_GlobalDescSetLayout;

	Camera* m_Camera;
	bool m_LockCursor = false;

	std::vector<Light> m_Lights;
	std::vector<Light> m_LightsSorted;
	uint32_t m_SpotLightIndex = 0;
	uint32_t m_NumDirLights = 0;
	uint32_t m_NumPointLights = 0;
	uint32_t m_NumSpotLights = 0;

	ParticleSystem m_ParticleSystem;
	ParticleSystemData m_ParticleSystemData;
};