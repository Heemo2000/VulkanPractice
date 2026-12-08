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
#include <filesystem>
#include <tinygltf/tiny_gltf_v3.h>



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

class Application
{
	constexpr static uint32_t VulkanVersion = VK_API_VERSION_1_4;
	constexpr static VkFormat ExpectedSwapchainFormat = VK_FORMAT_B8G8R8A8_SRGB;
	constexpr static VkFormat DepthFormat = VK_FORMAT_D32_SFLOAT;
	constexpr static uint32_t MaxFramesInFlight = 3;
	constexpr static size_t MaxTextures = 1024;
	constexpr static size_t MaxLights = 8;

public:
	Application() = delete;
	Application(const Application& instance) = delete;
	Application(const Application&& instance) = delete;
	Application(uint32_t width, uint32_t height);

public:
	bool Initialize();
	bool LoadData();
	void Run();
	void Shutdown();

private:
	static VkBool32 DebugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
								  VkDebugUtilsMessageTypeFlagsEXT messageType,
								  const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
								  void* pUserData);

private:
	void UpdateLights();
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
	bool CreateIndirectDrawBuffers();
	bool CreateResourceBuffers();

	VkCommandBuffer StartTransientCommandBuffer();
	std::pair<uint32_t, GPUBuffer> CreateImage(VkCommandBuffer commandBuffer, const Image& image);
	void SubmitTransientCommandBuffer(VkCommandBuffer commandBuffer);


	GPUBuffer CreateBuffer(VkBufferUsageFlags usage, size_t byteSize, bool mappable, VmaMemoryUsage memoryUsage);
	void MapCopyBufferData(const GPUBuffer& buffer, size_t bufferOffset, void* data, size_t byteSize);
	uint32_t AddBuffer(GPUBuffer& buffer);

	void UpdateTextureDescriptors();

	void LoadGLTF(const std::string& fileFolder, const std::string& fileName);
	void LoadImages(tg3_model model, std::vector<Image>& images, std::filesystem::path imagesDirPath);
	void UploadImages(const std::vector<Image>& images);

	std::vector<uint32_t> LoadSamplers(const tg3_model &model);
	std::vector<uint32_t> LoadTextures(const tg3_model& model, const std::vector<uint32_t>& imageIDs, const std::vector<uint32_t>& samplerIDs);
	std::vector<uint32_t> LoadMaterials(const tg3_model& model, const std::vector<uint32_t>& samplerIDs, std::vector<Image>& images);
	std::vector<uint32_t> LoadModels(const tg3_model& model, const std::vector<uint32_t> materialIDs);
	uint32_t NextGPUImage();


	uint32_t ImportNode(NodeWorld& nodeWorld, const tg3_model& model, int32_t nodeIndex, uint32_t parentID, uint32_t previousSiblingID, std::vector<uint32_t>& meshIDs);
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
	std::array<FrameResources, MaxFramesInFlight> m_FrameResources;

	uint32_t m_FrameIndex = 0;
	uint64_t m_NextSignalValue = MaxFramesInFlight + 1;

	std::vector<Vertex> m_Vertices;
	std::vector<uint32_t> m_Indices;
	std::vector<Mesh> m_Meshes;
	size_t m_VertOffset = 0;
	size_t m_IndexOffset = 0;
	

	uint32_t m_WhitePixelImageID = 0;

	std::vector<GPUImage> m_Images;
	std::vector<VkSampler> m_Samplers;
	std::vector<Texture> m_Textures;
	std::vector<Material> m_Materials;
	std::vector<GPUBuffer> m_Buffers;
	
	uint32_t m_VertexBufferID = 0;
	uint32_t m_IndexBufferID = 0;
	uint32_t m_MaterialBufferID = 0;

	NodeWorld m_NodeWorld;
	uint32_t m_RootNodeID = 0;
	uint32_t m_LastRootNodeID = 0;
	std::vector<std::pair<Node*, glm::mat4>> m_NodeRenderStack;

	VkDescriptorPool m_DescPool;
	VkDescriptorSet m_GlobalDescSet;
	VkDescriptorSetLayout m_GlobalDescSetLayout;

	Camera* m_Camera;
	bool m_LockCursor = false;

	int m_SpotLightIndex = -1;
	std::vector<Light> m_Lights;
	std::vector<Light> m_LightsSorted;
	uint32_t m_NumDirLights = 0;
	uint32_t m_NumPointLights = 0;
	uint32_t m_NumSpotLights = 0;


};