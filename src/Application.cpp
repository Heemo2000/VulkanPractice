#include "Application.h"
#include <SDL3/SDL.h>
#include <iostream>
#include <format>
#include <unordered_map>
#include <cstdio>
#include "Utils.h"
#include <stb_image/stb_image.h>
#include <glm/gtc/type_ptr.hpp>
Application::Application(uint32_t width, uint32_t height) : m_Width(width), m_Height(height)
{
}

bool Application::Initialize()
{
	
	if (!CreateWindow())
	{
		ShowError(m_Window,"Failed to initialize a window!!");
		return false;
	}

	m_NodeWorld.Initialize(1024);
	m_NodeRenderStack.reserve(128);
	m_Camera = new Camera(glm::vec3(0, 0, 0), 60.0f, 0.01f, 3000.0f);

	
	Light directionalLight;
	directionalLight.Type = LightType::Directional;
	directionalLight.Position = glm::vec3(0.0f);
	directionalLight.Color = glm::vec3(1.0f);
	directionalLight.Intensity = 1000.0f;
	directionalLight.IntensityFactor = 0.3f;
	directionalLight.Direction = glm::vec3(0.0f, -1.0f, -1.0f);

	Light pointLight;
	pointLight.Type = LightType::Point;
	pointLight.Position = glm::vec3(20.0f, 0.0f, 0.0f);
	pointLight.Color = glm::vec3(1.0f, 0.0f, 0.0f);
	pointLight.Intensity = 8000.0f;
	pointLight.Range = 40.0f;

	Light spotLight;
	spotLight.Type = LightType::Spot;
	spotLight.Position = glm::vec3(-5.0f, -1.0f, 0.0f);
	spotLight.Direction = glm::vec3(0.0f, -1.0f, 0.0f);
	spotLight.Color = glm::vec3(1.0f, 1.0f, 1.0f);
	spotLight.Intensity = 10000.0f;
	spotLight.InnerConeAngle = 0.0f;
	spotLight.OuterConeAngle = glm::radians(75.0f);

	m_Lights.push_back(directionalLight);
	m_Lights.push_back(pointLight);
	m_Lights.push_back(spotLight);
	m_SpotLightIndex = m_Lights.size() - 1;

	for (auto& light : m_Lights)
	{
		if (light.Type == LightType::Directional)
		{
			m_NumDirLights++;
		}
		else if (light.Type == LightType::Point)
		{
			m_NumPointLights++;
		}
		else if (light.Type == LightType::Spot)
		{
			m_NumSpotLights++;
		}
	}

	if (!CreateInstance())
	{
		ShowError(m_Window,"Error while creating an instance!!");
		return false;
	}

	if (!CreateSurface())
	{
		ShowError(m_Window,"Failed to create a surface!!");
		return false;
	}

	if (m_PhysicalDevice = FindPhysicalDevice(); m_PhysicalDevice == VK_NULL_HANDLE)
	{
		ShowError(m_Window,"Failed to find physical device");
		return false;
	}

	VkPhysicalDeviceProperties deviceProp{};
	vkGetPhysicalDeviceProperties(m_PhysicalDevice, &deviceProp);

	std::cout << "GPU we are using: " << deviceProp.deviceName << std::endl;
	std::cout << "Max Push Constants Size: " << deviceProp.limits.maxPushConstantsSize << std::endl;

	if (!FindGraphicsQueueIndex())
	{
		ShowError(m_Window,"Failed to get graphics queue index!!");
		return false;
	}

	std::cout << "Graphics Queue Index: " << m_GraphicsQueueIndex << std::endl;

	if (!CreateLogicalDevice(m_PhysicalDevice))
	{
		ShowError(m_Window,"Couldn't create a logical device for selected GPU!!");
		return false;
	}

	if (!InitializeVMA())
	{
		ShowError(m_Window,"Failed to initialize VMA!!");
		return false;
	}

	if (!CreateSwapchain(m_Width, m_Height))
	{
		ShowError(m_Window,"Couldn't create a swapchain!!");
		return false;
	}

	if (!CreateShaders())
	{
		ShowError(m_Window,"Failed to create shaders!!");
		return false;
	}

	if (!CreateDescriptorSets())
	{
		ShowError(m_Window, "Failed to create descriptor sets!!");
		return false;
	}

	if (m_Pipeline = CreateGraphicsPipeline(); m_Pipeline == VK_NULL_HANDLE)
	{
		ShowError(m_Window, "Failed to create graphics pipeline");
		return false;
	}

	if (!CreateSyncResources())
	{
		ShowError(m_Window, "Unable to create sync resources.");
		return false;
	}

	if (!CreateCommandBuffers())
	{
		ShowError(m_Window, "Unable to create command buffer stuff!!");
		return false;
	}

	if (!CreateIndirectDrawBuffers())
	{
		ShowError(m_Window, "Unable to create indirect draw buffers");
		return false;
	}

	if (!CreateResourceBuffers())
	{
		ShowError(m_Window, "Unable to create resource buffers!!");
		return false;
	}

	return true;
}

bool Application::LoadData()
{
	constexpr size_t vertexBufferBytes = 64 * 1024 * 1024; //64 MB vertex budget
	constexpr size_t indexBufferBytes = 32 * 1024 * 1024; //32 MB index budget
	constexpr size_t totalVertices = vertexBufferBytes / sizeof(Vertex);
	constexpr size_t totalIndices = indexBufferBytes / sizeof(uint32_t);

	m_Vertices.resize(totalVertices);
	m_Indices.resize(totalIndices);

	//Fallback 1x1 white texture base color texture
	uint32_t whitePixelData = 0xFFFFFFFF;
	Image whitePixel
	{
		.Width = 1,
		.Height = 1,
		.Channels = 4,
		.Usage = ImageUsage::SRGB,
		.Data = reinterpret_cast<unsigned char*>(&whitePixelData),
		.GpuImageID = NextGPUImage(),
		.SourcePath = "Fallback Image"
	};

	VkCommandBuffer whiteImageCmdBuffer = StartTransientCommandBuffer();
	auto [whiteImageID, whiteStagingBuffer] = CreateImage(whiteImageCmdBuffer, 
													      whitePixel);

	m_WhitePixelImageID = whiteImageID;
	SubmitTransientCommandBuffer(whiteImageCmdBuffer);
	vmaDestroyBuffer(m_Allocator, whiteStagingBuffer.Buffer, whiteStagingBuffer.Allocation);

	VkSamplerCreateInfo samplerInfo
	{
		.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
		.magFilter = VK_FILTER_NEAREST,
		.minFilter = VK_FILTER_NEAREST,
		.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
		.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT,
		.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
		.compareEnable = VK_FALSE
	};

	VkSampler sampler;
	if (vkCreateSampler(m_LogicalDevice, &samplerInfo, nullptr, &sampler) != VK_SUCCESS)
	{
		ShowError(m_Window, "Unable to create texture sampler");
		return false;
	}

	m_Samplers.push_back(sampler);
	uint32_t whiteSamplerID = m_Samplers.size();

	m_Textures.push_back(Texture
		{
			.Name = "Fallback Image",
			.ImageID = m_WhitePixelImageID,
			.SamplerID = whiteSamplerID
		});

	//LoadGLTF("mario_kart_8_deluxe_-_los_angeles_laps_tour", "scene.gltf");
	LoadGLTF("toy-car", "toy-car-without-cameras.gltf");
	//LoadGLTF("toy-car", "ToyCar.gltf");

	Node& root = m_NodeWorld.GetNode(m_RootNodeID);
	root.SetScale(glm::vec3(0.01f, 0.01f, 0.01f));
	//root.SetScale(glm::vec3(1.0));
	root.SetTranslation(glm::vec3(0.0f, -5.0f, 0.0f));

	

	GPUBuffer vertexBufferStage = CreateBuffer(VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 
											   vertexBufferBytes, 
											   true, 
											   VMA_MEMORY_USAGE_AUTO);
	if (!vertexBufferStage.Buffer)
	{
		ShowError(m_Window, "Error creating vertex staging buffer");
		return false;
	}

	GPUBuffer indexBufferStage = CreateBuffer(VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
											  indexBufferBytes,
											  true,
											  VMA_MEMORY_USAGE_AUTO);

	if (!indexBufferStage.Buffer)
	{
		ShowError(m_Window, "Error creating index staging buffer");
		return false;
	}

	GPUBuffer vertexBuffer = CreateBuffer(VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
		vertexBufferBytes,
		false,
		VMA_MEMORY_USAGE_AUTO);

	if (!vertexBuffer.Buffer)
	{
		ShowError(m_Window, "Error creating vertex buffer");
		return false;
	}

	m_VertexBufferID = AddBuffer(vertexBuffer);
	MapCopyBufferData(vertexBufferStage, 0, m_Vertices.data(), vertexBufferBytes);

	GPUBuffer indexBuffer = CreateBuffer(VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
		VK_BUFFER_USAGE_TRANSFER_DST_BIT,
		indexBufferBytes, 
		false, 
		VMA_MEMORY_USAGE_AUTO);

	if (!indexBuffer.Buffer)
	{
		ShowError(m_Window, "Error creating an index buffer");
		return false;
	}

	m_IndexBufferID = AddBuffer(indexBuffer);
	MapCopyBufferData(indexBufferStage, 0, m_Indices.data(), indexBufferBytes);

	VkCommandBuffer geoCommandBuffer = StartTransientCommandBuffer();
	VkBufferCopy bufferCopyVerts
	{
		.srcOffset = 0,
		.dstOffset = 0,
		.size = vertexBufferBytes
	};
	
	vkCmdCopyBuffer(geoCommandBuffer, vertexBufferStage.Buffer, vertexBuffer.Buffer, 1, &bufferCopyVerts);

	VkBufferCopy bufferCopyIndices
	{
		.srcOffset = 0,
		.dstOffset = 0,
		.size = indexBufferBytes
	};

	vkCmdCopyBuffer(geoCommandBuffer, indexBufferStage.Buffer, indexBuffer.Buffer, 1, &bufferCopyIndices);
	
	SubmitTransientCommandBuffer(geoCommandBuffer);
	
	vmaDestroyBuffer(m_Allocator, vertexBufferStage.Buffer, vertexBufferStage.Allocation);
	vmaDestroyBuffer(m_Allocator, indexBufferStage.Buffer, indexBufferStage.Allocation);

	UpdateTextureDescriptors();

	const size_t matDataBytes = m_Materials.size() * sizeof(Material);
	GPUBuffer materialBuffer = CreateBuffer(VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
		VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
		matDataBytes,
		true,
		VMA_MEMORY_USAGE_AUTO);

	if (!materialBuffer.Buffer)
	{
		ShowError(m_Window,"Error creating material buffer");
		return false;
	}

	m_MaterialBufferID = AddBuffer(materialBuffer);
	MapCopyBufferData(materialBuffer, 0, m_Materials.data(), matDataBytes);
	return true;
}

void Application::Run()
{
	m_Running = true;

	m_Camera->SetAspectRatio(static_cast<float>(m_Width) / static_cast<float>(m_Height));

	m_LightsSorted.resize(m_Lights.size());

	m_Lights[m_SpotLightIndex].Position = m_Camera->GetTranslation();
	m_Lights[m_SpotLightIndex].Direction = m_Camera->GetForward();

	const bool* keys = SDL_GetKeyboardState(nullptr);


	constexpr float moveSpeed = 10.0f;
	constexpr float rotateSpeedKB = 3.0f;
	constexpr float mouseSensitivity = 0.3f;

	constexpr float epsilon = 0.01f;
	constexpr float pitchLimit = glm::half_pi<float>() - epsilon;

	uint64_t prevTime = SDL_GetTicks();

	while (m_Running)
	{
		
		uint64_t nowTime = SDL_GetTicks();
		const float deltaTime = (nowTime - prevTime) / 1000.0f;
		prevTime = nowTime;

		

		SDL_Event event{ 0 };
		while (SDL_PollEvent(&event))
		{
			
			if (event.type == SDL_EVENT_QUIT)
			{
				m_Running = false;
				break;
			}
			else if (event.type == SDL_EVENT_WINDOW_RESIZED)
			{
				m_Width = event.display.data1;
				m_Height = event.display.data2;
				m_Camera->SetAspectRatio(static_cast<float>(m_Width) / static_cast<float>(m_Height));
				break;
			}

			else if (event.type == SDL_EVENT_MOUSE_MOTION && m_LockCursor)
			{
				m_Camera->SetYaw(m_Camera->GetYaw() - event.motion.xrel * mouseSensitivity * deltaTime);
				
				float requiredPitch = std::clamp(m_Camera->GetPitch() - event.motion.yrel * mouseSensitivity * deltaTime, -pitchLimit, pitchLimit);
				m_Camera->SetPitch(requiredPitch);
			}

			else if (event.type == SDL_EVENT_KEY_DOWN)
			{
				if (keys[SDL_SCANCODE_ESCAPE])
				{
					m_LockCursor = !m_LockCursor;
					SDL_SetWindowRelativeMouseMode(m_Window, m_LockCursor);
					if (m_LockCursor)
					{
						SDL_WarpMouseInWindow(m_Window, static_cast<float>(m_Width) / 2.0f, static_cast<float>(m_Height) / 2.0f);
						SDL_SetWindowRelativeMouseMode(m_Window, true);
					}
				}
			}
		}

		if (m_LockCursor)
		{
			if (keys[SDL_SCANCODE_A])
			{
				glm::vec3 translation = m_Camera->GetTranslation() - m_Camera->GetRight() * moveSpeed * deltaTime;
				m_Camera->SetTranslation(translation);
			}

			if (keys[SDL_SCANCODE_D])
			{
				glm::vec3 translation = m_Camera->GetTranslation() + m_Camera->GetRight() * moveSpeed * deltaTime;
				m_Camera->SetTranslation(translation);
			}

			if (keys[SDL_SCANCODE_W])
			{
				glm::vec3 translation = m_Camera->GetTranslation() + m_Camera->GetForward() * moveSpeed * deltaTime;
				m_Camera->SetTranslation(translation);
			}

			if (keys[SDL_SCANCODE_S])
			{
				glm::vec3 translation = m_Camera->GetTranslation() - m_Camera->GetForward() * moveSpeed * deltaTime;
				m_Camera->SetTranslation(translation);
			}

			if (keys[SDL_SCANCODE_UP])
			{
				float requiredPitch = m_Camera->GetPitch() + rotateSpeedKB * deltaTime;
				requiredPitch = std::clamp(requiredPitch, -pitchLimit, pitchLimit);
				m_Camera->SetPitch(requiredPitch);
			}

			if (keys[SDL_SCANCODE_DOWN])
			{
				float requiredPitch = m_Camera->GetPitch() - rotateSpeedKB * deltaTime;
				requiredPitch = std::clamp(requiredPitch, -pitchLimit, pitchLimit);
				m_Camera->SetPitch(requiredPitch);
			}

			if (keys[SDL_SCANCODE_F])
			{
				m_Lights[m_SpotLightIndex].Intensity = (m_Lights[m_SpotLightIndex].Intensity > 0.0f) ? 0.0f : 2000.0f;
			}

			m_Lights[m_SpotLightIndex].Position = m_Camera->GetTranslation();
			m_Lights[m_SpotLightIndex].Direction = m_Camera->GetForward();
		}

		

		Render();
	}
}

void Application::Shutdown()
{
	if (m_LogicalDevice != VK_NULL_HANDLE)
	{
		vkDeviceWaitIdle(m_LogicalDevice);
	}
	
	if (m_GlobalDescSetLayout != VK_NULL_HANDLE)
	{
		vkDestroyDescriptorSetLayout(m_LogicalDevice, m_GlobalDescSetLayout, nullptr);
	}

	if (m_DescPool != VK_NULL_HANDLE)
	{
		vkDestroyDescriptorPool(m_LogicalDevice, m_DescPool, nullptr);
	}


	for (GPUImage& image : m_Images)
	{
		vkDestroyImageView(m_LogicalDevice, image.View, nullptr);
		vkDestroyImage(m_LogicalDevice, image.Image, nullptr);
		vmaFreeMemory(m_Allocator, image.Allocation);
	}

	for (VkSampler& sampler : m_Samplers)
	{
		vkDestroySampler(m_LogicalDevice, sampler, nullptr);
	}

	for (GPUBuffer& buffer : m_Buffers)
	{
		vkDestroyBuffer(m_LogicalDevice, buffer.Buffer, nullptr);
		vmaFreeMemory(m_Allocator, buffer.Allocation);
	}

	for (FrameResources& resources : m_FrameResources)
	{
		vkDestroyCommandPool(m_LogicalDevice, resources.CommandPool, nullptr);
		vkDestroySemaphore(m_LogicalDevice, resources.ImageAcquiredSemaphore, nullptr);

		vmaUnmapMemory(m_Allocator, resources.IndirectDrawBuffer.Allocation);
		vkDestroyBuffer(m_LogicalDevice, resources.IndirectDrawBuffer.Buffer, nullptr);
		vmaFreeMemory(m_Allocator, resources.IndirectDrawBuffer.Allocation);


		vmaUnmapMemory(m_Allocator, resources.RenderItemBuffer.Allocation);
		vkDestroyBuffer(m_LogicalDevice, resources.RenderItemBuffer.Buffer, nullptr);
		vmaFreeMemory(m_Allocator, resources.RenderItemBuffer.Allocation);


		vkDestroyBuffer(m_LogicalDevice, resources.LightBuffer.Buffer, nullptr);
		vmaFreeMemory(m_Allocator, resources.LightBuffer.Allocation);
	}

	vkDestroyCommandPool(m_LogicalDevice, m_TransientCommandPool, nullptr);

	if (m_TimelineSemaphore != VK_NULL_HANDLE)
	{
		vkDestroySemaphore(m_LogicalDevice, m_TimelineSemaphore, nullptr);
	}



	if (m_PipelineLayout != VK_NULL_HANDLE)
	{
		vkDestroyPipelineLayout(m_LogicalDevice, m_PipelineLayout, nullptr);
	}

	if (m_Pipeline != VK_NULL_HANDLE)
	{
		vkDestroyPipeline(m_LogicalDevice, m_Pipeline, nullptr);
	}

	if (m_FragmentShader != VK_NULL_HANDLE)
	{
		vkDestroyShaderModule(m_LogicalDevice, m_FragmentShader, nullptr);
	}

	if (m_VertexShader != VK_NULL_HANDLE)
	{
		vkDestroyShaderModule(m_LogicalDevice, m_VertexShader, nullptr);
	}


	DestroySwapchain();
	

	if (m_Allocator != nullptr)
	{
		vmaDestroyAllocator(m_Allocator);
	}

	if (m_LogicalDevice != VK_NULL_HANDLE)
	{
		vkDestroyDevice(m_LogicalDevice, nullptr);
	}

	if (m_Surface != VK_NULL_HANDLE)
	{
		vkDestroySurfaceKHR(m_Instance, m_Surface, nullptr);
	}

	
	if (m_Instance != VK_NULL_HANDLE)
	{
		vkDestroyInstance(m_Instance, nullptr);
	}

	volkFinalize();

	delete m_Camera;

	if (m_Window)
	{
		SDL_DestroyWindow(m_Window);
	}

	SDL_Quit();
}

VkBool32 Application::DebugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity, VkDebugUtilsMessageTypeFlagsEXT messageType, const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserData)
{
	if (messageSeverity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
	{
		std::cout << std::endl;
		std::cout << "Validation: " << pCallbackData->pMessage << std::endl;
		std::cout << std::endl;
	}
	return VK_FALSE;
}

void Application::UpdateLights()
{

}

void Application::Render()
{
	if (m_RequireSwapchainRecreate)
	{
		vkDeviceWaitIdle(m_LogicalDevice);
		DestroySwapchain();
		CreateSwapchain(m_Width, m_Height);
		m_RequireSwapchainRecreate = false;
	}

	const uint32_t frameResultIndex = m_FrameIndex++ % MaxFramesInFlight;
	const uint64_t signalValue = m_NextSignalValue++;
	const uint64_t waitValue = signalValue - MaxFramesInFlight;

	VkSemaphoreWaitInfo waitInfo
	{
		.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO,
		.semaphoreCount = 1,
		.pSemaphores = &m_TimelineSemaphore,
		.pValues = &waitValue
	};

	vkWaitSemaphores(m_LogicalDevice, &waitInfo, UINT64_MAX);

	//Now we can safely record commands.
	//Get the resources for this frame.
	FrameResources& resource = m_FrameResources[frameResultIndex];
	vkResetCommandPool(m_LogicalDevice, resource.CommandPool, 0);


	VkSemaphore imageAcquireSemaphore = m_FrameResources[frameResultIndex].ImageAcquiredSemaphore;
	uint32_t imageIndex = 0;
	VkResult acquireResult = vkAcquireNextImageKHR(m_LogicalDevice, 
												   m_Swapchain, 
												   UINT64_MAX, 
												   imageAcquireSemaphore, 
												   VK_NULL_HANDLE, 
												   &imageIndex);

	//Handle resize and out-of-date images, may need swapchain recreate.
	if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR)
	{
		m_RequireSwapchainRecreate = true;
		return;
	}
	//can render this frame, recreate next-time around.
	else if (acquireResult == VK_SUBOPTIMAL_KHR)
	{
		m_RequireSwapchainRecreate = true;
	}

	glm::mat4 viewProjMat = m_Camera->GetProjectionMatrix() * m_Camera->GetViewMatrix();

	m_NodeRenderStack.clear();
	uint32_t nodeID = m_RootNodeID;
	while (nodeID)
	{
		Node& node = m_NodeWorld.GetNode(nodeID);
		

		m_NodeRenderStack.push_back({ &node, glm::mat4(1.0f) });
		nodeID = node.NextSiblingID;
	}

	uint32_t drawIndex = 0;
	while (!m_NodeRenderStack.empty())
	{
		auto [node, parentTransform] = m_NodeRenderStack.back();
		m_NodeRenderStack.pop_back();

		glm::mat4 worldMat = parentTransform * node->GetTransform();


		if (node->MeshID)
		{
			Mesh& mesh = m_Meshes[node->MeshID - 1];
			for (SubMesh &subMesh : mesh.SubMeshes)
			{
				resource.IndirectDrawPtr[drawIndex] = VkDrawIndexedIndirectCommand
				{
					.indexCount = static_cast<uint32_t>(subMesh.IndexCount),
					.instanceCount = 1,
					.firstIndex = static_cast<uint32_t>(subMesh.IndexStart),
					.vertexOffset = static_cast<int32_t>(subMesh.VertexStart),
					.firstInstance = drawIndex
				};

				resource.RenderItemPtr[drawIndex] = RenderItem
				{
					.WVP = viewProjMat * worldMat,
					.WorldMatrix = worldMat,
					.MaterialIndex = subMesh.MaterialID - 1
				};

				//std::printf("\nDraw Index : %d \n", drawIndex);
				drawIndex++;
			}
		}

		uint32_t childNodeID = node->FirstChildID;
		while (childNodeID)
		{
			Node& child = m_NodeWorld.GetNode(childNodeID);
			m_NodeRenderStack.push_back({ &child, worldMat });
			childNodeID = child.NextSiblingID;
		}
	}

	VkCommandBufferBeginInfo commandBeginInfo
	{
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
		.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
	};

	vkBeginCommandBuffer(resource.CommandBuffer, &commandBeginInfo);

	std::array<VkImageMemoryBarrier2, 2> layoutBarriers
	{
		VkImageMemoryBarrier2
		{
			.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
			.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
			.srcAccessMask = 0,
			.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
			.dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
			.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
			.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
			.image = m_SwapchainImages[imageIndex],
			.subresourceRange
			{
				.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
				.baseMipLevel = 0,
				.levelCount = 1,
				.baseArrayLayer = 0,
				.layerCount = 1
			}
		},
		VkImageMemoryBarrier2
		{
			.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
			.srcStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT,
			.srcAccessMask = 0,
			.dstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
			.dstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
			.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
			.newLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
			.image = m_DepthImage,
			.subresourceRange
			{
				.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
				.baseMipLevel = 0,
				.levelCount = 1,
				.baseArrayLayer = 0,
				.layerCount = 1
			}
		}
	};
	
	VkDependencyInfo dependencyInfo
	{
		.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
		.imageMemoryBarrierCount = static_cast<uint32_t>(layoutBarriers.size()),
		.pImageMemoryBarriers = layoutBarriers.data()
	};

	vkCmdPipelineBarrier2(resource.CommandBuffer, &dependencyInfo);

	//Setup the attachments (color and depth) and begin rendering (dynamic).
	VkRenderingAttachmentInfo colorAttachInfo
	{
		.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
		.imageView = m_SwapchainImageViews[imageIndex],
		.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
		.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,//clear the image
		.storeOp = VK_ATTACHMENT_STORE_OP_STORE,//keep data for presentation
		.clearValue
		{
			.color {0.01f, 0.01f, 0.01f, 1.0f}
		}
	};

	VkRenderingAttachmentInfo depthAttachInfo
	{
		.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
		.imageView = m_DepthImageView,
		.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
		.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,//clear the depth data
		.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, //don't care after rendering
		.clearValue
		{
			.depthStencil
			{
				.depth = 1.0f,
				.stencil = 0
			}
		}
	};

	VkRenderingInfo renderingInfo
	{
		.sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
		.renderArea
		{
			.offset {.x = 0, .y = 0},
			.extent { .width = m_SwapchainWidth, .height = m_SwapchainHeight }
		},
		.layerCount = 1,
		.colorAttachmentCount = 1,
		.pColorAttachments = &colorAttachInfo,
		.pDepthAttachment = &depthAttachInfo
	};

	vkCmdBindDescriptorSets(resource.CommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		m_PipelineLayout, 0, 1, &m_GlobalDescSet, 0, nullptr);

	FrameConstants frameConstants;
	GPUBuffer& vertexBuffer = m_Buffers[m_VertexBufferID - 1];
	GPUBuffer& materialBuffer = m_Buffers[m_MaterialBufferID - 1];

	frameConstants.VertexBufferAddress = vertexBuffer.DeviceAddress;
	frameConstants.MaterialBufferAddress = materialBuffer.DeviceAddress;
	frameConstants.RenderItemsAddress = resource.RenderItemBuffer.DeviceAddress;
	frameConstants.LightBufferAddress = resource.LightBuffer.DeviceAddress;

	frameConstants.CamPosition = m_Camera->GetTranslation();

	frameConstants.NumDirLights = m_NumDirLights;
	frameConstants.NumPointLights = m_NumPointLights;
	frameConstants.NumSpotLights = m_NumSpotLights;

	vkCmdPushConstants(resource.CommandBuffer, m_PipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
		0, sizeof(FrameConstants), &frameConstants);

	GPUBuffer& indexBuffer = m_Buffers[m_IndexBufferID - 1];
	vkCmdBindIndexBuffer(resource.CommandBuffer, indexBuffer.Buffer, 0, VK_INDEX_TYPE_UINT32);

	std::copy(m_Lights.begin(), m_Lights.end(), m_LightsSorted.begin());
	std::sort(m_LightsSorted.begin(), m_LightsSorted.end(),
		[](const Light& l1, const Light& l2)
		{
			return static_cast<LightType>(l1.Type) < static_cast<LightType>(l2.Type);
		});

	MapCopyBufferData(resource.LightBuffer, 0, m_LightsSorted.data(), m_LightsSorted.size() * sizeof(Light));


	//Began dynamic rendering
	vkCmdBeginRendering(resource.CommandBuffer, &renderingInfo);
	{
		VkViewport viewport
		{
			.x = 0,
			.y = static_cast<float>(m_SwapchainHeight),
			.width = static_cast<float>(m_SwapchainWidth),
			.height = -static_cast<float>(m_SwapchainHeight),
			.minDepth = 0,
			.maxDepth = 1
		};

		vkCmdSetViewport(resource.CommandBuffer, 0, 1, &viewport);

		VkRect2D scissor
		{
			.offset {.x = 0, .y = 0},
			.extent {.width = m_SwapchainWidth, .height = m_SwapchainHeight}
		};

		vkCmdSetScissor(resource.CommandBuffer, 0, 1, &scissor);

		//Draw our triangle
		vkCmdBindPipeline(resource.CommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, m_Pipeline);
		//vkCmdDraw(resource.CommandBuffer, 3, 1, 0, 0);
		vkCmdDrawIndexedIndirect(resource.CommandBuffer, 
								 resource.IndirectDrawBuffer.Buffer, 
							     0, 
								 drawIndex, 
								 sizeof(VkDrawIndexedIndirectCommand));
	}

	vkCmdEndRendering(resource.CommandBuffer);
	
	//Transition attachment from color attachment to presentation so that we can show it.
	VkImageMemoryBarrier2 presentationLayoutBarrier
	{
		.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
		.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
		.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
		.dstStageMask = VK_PIPELINE_STAGE_2_NONE, //cache is flushed, layout is transmitted
		.dstAccessMask = 0,
		.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
		.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
		.image = m_SwapchainImages[imageIndex],
		.subresourceRange
		{
			.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
			.baseMipLevel = 0,
			.levelCount = 1,
			.baseArrayLayer = 0,
			.layerCount = 1
		}
	};
	
	VkDependencyInfo presentationDependencyInfo
	{
		.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
		.imageMemoryBarrierCount = 1,
		.pImageMemoryBarriers = &presentationLayoutBarrier
	};

	vkCmdPipelineBarrier2(resource.CommandBuffer, &presentationDependencyInfo);

	vkEndCommandBuffer(resource.CommandBuffer);

	VkSemaphoreSubmitInfo imageAcquireWaitInfo
	{
		.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
		.semaphore = imageAcquireSemaphore,
		.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT //Wait before drawing to image
	};

	// signal that the image can be presented
	//Render work complete signal

	std::array<VkSemaphoreSubmitInfo, 2> semaphoreSignals
	{
		VkSemaphoreSubmitInfo
		{
			.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
			.semaphore = m_RenderCompleteSemaphores[imageIndex],
			.stageMask = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT
		},
		VkSemaphoreSubmitInfo
		{
			.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
			.semaphore = m_TimelineSemaphore,
			.value = signalValue,
			.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT
		}
	};


	VkCommandBufferSubmitInfo commandSubmitInfo
	{
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
		.commandBuffer = resource.CommandBuffer
	};

	VkSubmitInfo2 submitInfo
	{
		.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
		.waitSemaphoreInfoCount = 1,
		.pWaitSemaphoreInfos = &imageAcquireWaitInfo, //ensure that image is ready
		.commandBufferInfoCount = 1,
		.pCommandBufferInfos = &commandSubmitInfo,
		.signalSemaphoreInfoCount = static_cast<uint32_t>(semaphoreSignals.size()),
		.pSignalSemaphoreInfos = semaphoreSignals.data()
	};

	vkQueueSubmit2(m_GraphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);

	VkPresentInfoKHR presentInfo
	{
		.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
		.waitSemaphoreCount = 1,
		.pWaitSemaphores = &m_RenderCompleteSemaphores[imageIndex],
		.swapchainCount = 1,
		.pSwapchains = &m_Swapchain,
		.pImageIndices = &imageIndex,
		.pResults = nullptr
	};

	vkQueuePresentKHR(m_GraphicsQueue, &presentInfo);
}

void Application::DestroySwapchain()
{
	for (size_t i = 0; i < m_SwapchainImageViews.size(); i++)
	{
		vkDestroyImageView(m_LogicalDevice, m_SwapchainImageViews[i], nullptr);
	}

	m_SwapchainImageViews.clear();

	for (size_t i = 0; i < m_RenderCompleteSemaphores.size(); i++)
	{
		vkDestroySemaphore(m_LogicalDevice, m_RenderCompleteSemaphores[i], nullptr);
	}


	if (m_Swapchain != VK_NULL_HANDLE)
	{
		vkDestroySwapchainKHR(m_LogicalDevice, m_Swapchain, nullptr);
		m_Swapchain = nullptr;
	}


	if (m_DepthImageView != VK_NULL_HANDLE)
	{
		vkDestroyImageView(m_LogicalDevice, m_DepthImageView, nullptr);
		vmaDestroyImage(m_Allocator, m_DepthImage, m_DepthImageAllocation);
		m_DepthImageView = nullptr;
	}
}

bool Application::CreateWindow()
{
	//First, we initialize SDL with video support.
	if (!SDL_Init(SDL_INIT_VIDEO))
	{
		ShowError(m_Window,"Failed to initialize SDL!!");
		return false;
	}

	//Then, create a window with Vulkan support.
	m_Window = SDL_CreateWindow("GLTF Model loading", m_Width, m_Height, SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN);
	if (m_Window == nullptr)
	{
		ShowError(m_Window,"Can't create a window!!");
		return false;
	}
	return true;
}

bool Application::CreateInstance()
{
	//First initialize the Volk Library.
	if (volkInitialize() != VK_SUCCESS)
	{
		ShowError(m_Window,"Failed to initialize Vulkan!!");
		return false;
	}
	
	//Setup app info for making an instance
	VkApplicationInfo appInfo
	{
		.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
		.pApplicationName = "Simple Triangle",
		.applicationVersion = VK_MAKE_API_VERSION(0,0,1,0),
		.engineVersion = VK_MAKE_API_VERSION(0,0,1,0),
		.apiVersion = VulkanVersion
	};

	//This is Debug Messenger Create Info, this is helpful in setting up a debugger which
	//we can use for checking various types of warnings and errors.

	const VkDebugUtilsMessengerCreateInfoEXT debugMessengerCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
		
		.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
						   VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
						   VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,

		.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT |
					   VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT,

		.pfnUserCallback = DebugCallback,

		.pUserData = this
	};


	//First, grab instance extensions from SDL, which are actually features that 
	//extend the global functionality of Vulkan API.
	//Because Vulkan is entirely platform-agnostic, the
	//core API doesn't know how to talk to your OS's window manager
	//or how to output debug messages
	//Instance extensions bridge this gap.

	uint32_t instanceExtensionsCount = 0;
	const char* const* instanceExtensions = SDL_Vulkan_GetInstanceExtensions(&instanceExtensionsCount);

	std::cout << "Instance Extensions: " << std::endl;

	for (int i = 0; i < instanceExtensionsCount; i++)
	{
		std::cout << instanceExtensions[i] << std::endl;
	}

	std::cout << std::endl;
	std::vector<const char*> extensions(instanceExtensions, instanceExtensions + instanceExtensionsCount);
	
	//As I have talked before, Vulkan is platform-agnostic, it doesn't know about how to output messages.
	//So, we will push one identifier, called VK_EXT_DEBUG_UTILS_EXTENSION_NAME.
	extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

	//Now, we will request some layers, in which we request validation layers.
	//Validation layers are responsible for checking the warnings and errors.

	//Note that, validation layers and debug messenger are different.
	//Vulkan keeps them separate for modularity, performance and flexibility.
	std::vector<const char*> requestedLayers
	{
		"VK_LAYER_KHRONOS_validation"
	};

	VkInstanceCreateInfo instanceCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
		.pNext = &debugMessengerCreateInfo,
		.pApplicationInfo = &appInfo,
		
		.enabledLayerCount = static_cast<uint32_t>(requestedLayers.size()),
		.ppEnabledLayerNames = requestedLayers.data(),

		.enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
		.ppEnabledExtensionNames = extensions.data()
	};

	if (vkCreateInstance(&instanceCreateInfo, nullptr, &m_Instance) != VK_SUCCESS)
	{
		ShowError(m_Window,"Failed to create an instance!!");
		return false;
	}

	//This call loads all required global and instance-level functions for Vulkan instance.
	//If we don't call this, then any subsequent call to Vulkan would result in failure.
	volkLoadInstance(m_Instance);

	return true;
}

bool Application::CreateSurface()
{
	if (!SDL_Vulkan_CreateSurface(m_Window, m_Instance, nullptr, &m_Surface))
	{
		return false;
	}
	return true;
}

VkPhysicalDevice Application::FindPhysicalDevice()
{
	uint32_t physicalDeviceCount = 0;
	vkEnumeratePhysicalDevices(m_Instance, &physicalDeviceCount, VK_NULL_HANDLE);

	if (physicalDeviceCount == 0)
	{
		return VK_NULL_HANDLE;
	}

	std::vector<VkPhysicalDevice> physicalDevices(physicalDeviceCount);

	vkEnumeratePhysicalDevices(m_Instance, &physicalDeviceCount, physicalDevices.data());

	VkPhysicalDevice finalDeviceToUse = physicalDevices[0];

	for (VkPhysicalDevice& device : physicalDevices)
	{
		VkPhysicalDeviceProperties deviceProp{};
		vkGetPhysicalDeviceProperties(device, &deviceProp);

		if (deviceProp.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU)
		{
			finalDeviceToUse = device;
			break;
		}
	}

	for (VkPhysicalDevice& device : physicalDevices)
	{
		VkPhysicalDeviceProperties deviceProp{};
		vkGetPhysicalDeviceProperties(device, &deviceProp);
		
		if (deviceProp.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
		{
			finalDeviceToUse = device;
			break;
		}
	}


	//Search for compatible surface format.
	uint32_t surfaceFormatsCount = 0;
	vkGetPhysicalDeviceSurfaceFormatsKHR(finalDeviceToUse, m_Surface, &surfaceFormatsCount, VK_NULL_HANDLE);

	std::vector<VkSurfaceFormatKHR> surfaceFormats(surfaceFormatsCount);
	vkGetPhysicalDeviceSurfaceFormatsKHR(finalDeviceToUse, m_Surface, &surfaceFormatsCount, surfaceFormats.data());
	
	//If we get the expected swapchain format, then it's good,
	//otherwise, we will just set required swapchain format to the first one supported format.
	for (const VkSurfaceFormatKHR& surfaceFormat : surfaceFormats)
	{
		if (surfaceFormat.format == ExpectedSwapchainFormat)
		{
			m_RequiredSwapchainFormat = ExpectedSwapchainFormat;
			break;
		}
	}

	if (m_RequiredSwapchainFormat == VK_FORMAT_UNDEFINED)
	{
		m_RequiredSwapchainFormat = surfaceFormats[0].format;
	}

	return finalDeviceToUse;
}

bool Application::FindGraphicsQueueIndex()
{
	uint32_t queueFamilyPropertyCount = 0;
	vkGetPhysicalDeviceQueueFamilyProperties2(m_PhysicalDevice, &queueFamilyPropertyCount, VK_NULL_HANDLE);
	
	std::vector<VkQueueFamilyProperties2> queueFamilyProperties(queueFamilyPropertyCount, {VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2});

	vkGetPhysicalDeviceQueueFamilyProperties2(m_PhysicalDevice, &queueFamilyPropertyCount, queueFamilyProperties.data());

	int index = 0;
	for (const VkQueueFamilyProperties2& prop : queueFamilyProperties)
	{
		VkBool32 hasPresentationSupport = VK_FALSE;
		vkGetPhysicalDeviceSurfaceSupportKHR(m_PhysicalDevice, index, m_Surface, &hasPresentationSupport);
		if (hasPresentationSupport && (prop.queueFamilyProperties.queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0)
		{
			m_GraphicsQueueIndex = index;
			return true;
		}
		index++;
	}


	m_GraphicsQueueIndex = -1;
	return false;
}

bool Application::CreateLogicalDevice(VkPhysicalDevice physicalDevice)
{
	//Here, we will ask for what features will the current GPU can support.

	VkPhysicalDeviceVulkan14Features vk14Features
	{
		.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES,
		.pNext = nullptr
	};

	VkPhysicalDeviceVulkan13Features vk13Features
	{
		.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
		.pNext = &vk14Features
	};

	VkPhysicalDeviceVulkan12Features vk12Features
	{
		.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
		.pNext = &vk13Features
	};

	VkPhysicalDeviceFeatures2 vk11Features
	{
		.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
		.pNext = &vk12Features
	};

	vkGetPhysicalDeviceFeatures2(m_PhysicalDevice, &vk11Features);

	if (!vk14Features.hostImageCopy ||
		!vk13Features.dynamicRendering || !vk13Features.synchronization2 || 
		!vk12Features.timelineSemaphore || !vk12Features.bufferDeviceAddress || 
		!vk12Features.scalarBlockLayout || !vk12Features.descriptorIndexing || !vk12Features.descriptorBindingSampledImageUpdateAfterBind || !vk12Features.descriptorBindingPartiallyBound || !vk12Features.runtimeDescriptorArray || !vk12Features.shaderSampledImageArrayNonUniformIndexing ||
		!vk11Features.features.drawIndirectFirstInstance || !vk11Features.features.multiDrawIndirect || !vk11Features.features.shaderInt64)
	{
		if (!vk14Features.hostImageCopy)
		{
			ShowError(m_Window, "Your GPU doesn't support host image copy");
		}

		if (!vk13Features.dynamicRendering)
		{
			ShowError(m_Window,"Your GPU doesn't support dynamic rendering");
		}

		if (!vk13Features.synchronization2)
		{
			ShowError(m_Window,"Your GPU doesn't support Synchronization2");
		}

		if (!vk12Features.timelineSemaphore)
		{
			ShowError(m_Window,"Your GPU doesn't support Timeline Semaphores");
		}

		if (!vk12Features.bufferDeviceAddress)
		{
			ShowError(m_Window, "Your GPU doesn't support buffer device address. What the actual F!");
		}

		if (!vk12Features.scalarBlockLayout)
		{
			ShowError(m_Window, "Your GPU doesn't support scaler block layout");
		}

		if (!vk12Features.descriptorIndexing)
		{
			ShowError(m_Window, "Your GPU doesn't support descriptor indexing");
		}

		if (!vk12Features.descriptorBindingSampledImageUpdateAfterBind)
		{
			ShowError(m_Window, "Your GPU doesn't support descriptor binding sampled image update after bind");
		}

		if (!vk12Features.descriptorBindingPartiallyBound)
		{
			ShowError(m_Window, "Your GPU doesn't support descriptor binding partially bound");
		}

		if (!vk12Features.runtimeDescriptorArray)
		{
			ShowError(m_Window, "Your GPU doesn't support runtime descriptor array");
		}

		if (!vk12Features.shaderSampledImageArrayNonUniformIndexing)
		{
			ShowError(m_Window, "Your GPU doesn't support shader sampled image array non uniform indexing");
		}

		if (!vk11Features.features.drawIndirectFirstInstance)
		{
			ShowError(m_Window, "Your GPU doesn't support draw indirect first instance");
		}

		if (!vk11Features.features.multiDrawIndirect)
		{
			ShowError(m_Window, "Your GPU doesn't support multi draw indirect. What the actual F!");
		}

		if (!vk11Features.features.shaderInt64)
		{
			ShowError(m_Window, "Your GPU doesn't support shader int 64. What the actual F!");
		}

		return false;
	}

	//Here, we will ask for what features will the current GPU will support for the application.
	//Remember, request only needed features, not more than that, otherwise, your GPU may explode. Who knows ?
	VkPhysicalDeviceVulkan14Features vk14FeaturesToSupport
	{
		.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES,
		.pNext = nullptr,
		.hostImageCopy = VK_TRUE,
	};

	VkPhysicalDeviceVulkan13Features vk13FeaturesToSupport
	{
		.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
		.pNext = &vk14FeaturesToSupport,
		.synchronization2 = VK_TRUE,
		.dynamicRendering = VK_TRUE
	};

	VkPhysicalDeviceVulkan12Features vk12FeaturesToSupport
	{
		.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
		.pNext = &vk13FeaturesToSupport,
		.descriptorIndexing = VK_TRUE,
		.shaderSampledImageArrayNonUniformIndexing = VK_TRUE,
		.descriptorBindingSampledImageUpdateAfterBind = VK_TRUE,
		.descriptorBindingPartiallyBound = VK_TRUE,
		.runtimeDescriptorArray = VK_TRUE,
		.scalarBlockLayout = VK_TRUE,
		.timelineSemaphore = VK_TRUE,
		.bufferDeviceAddress = VK_TRUE,
	};

	VkPhysicalDeviceFeatures2 vk11FeaturesToSupport
	{
		.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
		.pNext = &vk12FeaturesToSupport,
		.features
		{
			.multiDrawIndirect = VK_TRUE,
			.drawIndirectFirstInstance = VK_TRUE,
			.shaderInt64 = VK_TRUE
		}
	};

	//Request the queues we will be using.
	std::vector<float> queuePriorities{ 1.0f };
	VkDeviceQueueCreateInfo graphicsQueueInfo
	{
		.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
		.queueFamilyIndex = m_GraphicsQueueIndex,
		.queueCount = 1,
		.pQueuePriorities = queuePriorities.data()
	};

	//Get the device extensions.
	std::vector<const char*> deviceExtensions{ VK_KHR_SWAPCHAIN_EXTENSION_NAME };

	//Now, we will create logical device based on create info.
	const VkDeviceCreateInfo deviceCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
		.pNext = &vk11FeaturesToSupport, //We have set 'features to support' here, since the type is VkPhysicalDeviceFeatures2 and also we provide a chain of features, 
										 //not just a single feature to support.
		.queueCreateInfoCount = 1,
		.pQueueCreateInfos = &graphicsQueueInfo,
		.enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size()),
		.ppEnabledExtensionNames = deviceExtensions.data(),
		.pEnabledFeatures = nullptr
	};


	if (vkCreateDevice(m_PhysicalDevice, &deviceCreateInfo, nullptr, &m_LogicalDevice) != VK_SUCCESS)
	{
		return false;
	}

	vkGetDeviceQueue(m_LogicalDevice, m_GraphicsQueueIndex, 0, &m_GraphicsQueue);

	if (m_GraphicsQueue == VK_NULL_HANDLE)
	{
		ShowError(m_Window,"Couldn't get the graphics queue");
		return false;
	}

	return true;
}

bool Application::InitializeVMA()
{
	VmaVulkanFunctions funcInfo{};

	const VmaAllocatorCreateInfo allocatorCreateInfo
	{
		.flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT, // It simply means that we can access VRAM directly via pointers.
		.physicalDevice = m_PhysicalDevice,
		.device = m_LogicalDevice,
		.pVulkanFunctions = &funcInfo,
		.instance = m_Instance,
		.vulkanApiVersion = VulkanVersion
	};

	vmaImportVulkanFunctionsFromVolk(&allocatorCreateInfo, &funcInfo);
	
	if (vmaCreateAllocator(&allocatorCreateInfo, &m_Allocator) != VK_SUCCESS)
	{
		ShowError(m_Window,"Could not create VMA allocator!!");
		return false;
	}
	return true;
}

bool Application::CreateSwapchain(uint32_t width, uint32_t height)
{
	m_SwapchainWidth = width;
	m_SwapchainHeight = height;

	//We request the number of images using surface capabilities.
	VkSurfaceCapabilitiesKHR surfaceCaps{};
	if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_PhysicalDevice, m_Surface, &surfaceCaps) != VK_SUCCESS)
	{
		ShowError(m_Window,"Couldn't get surface capabilities");
		return false;
	}

	uint32_t requestedImageCount = std::max(2u, surfaceCaps.minImageCount);
	//If maxImageCount is 0, then we can ask for unlimited number of images.
	//But if it's value is other than 0, then clamp to minimum of requestedImageCount and maxImageCount.
	if (surfaceCaps.maxImageCount > 0)
	{
		requestedImageCount = std::min(requestedImageCount, surfaceCaps.maxImageCount);
	}

	//Now, create the swapchain.
	VkSwapchainCreateInfoKHR swapchainCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
		.surface = m_Surface,
		.minImageCount = requestedImageCount,
		.imageFormat = m_RequiredSwapchainFormat,
		.imageColorSpace = VK_COLORSPACE_SRGB_NONLINEAR_KHR,
		.imageExtent { .width = m_SwapchainWidth, .height = m_SwapchainHeight },
		.imageArrayLayers = 1,
		.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
		.preTransform = surfaceCaps.currentTransform,
		.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
		.presentMode = VK_PRESENT_MODE_FIFO_KHR
	};

	if (vkCreateSwapchainKHR(m_LogicalDevice, &swapchainCreateInfo, nullptr, &m_Swapchain) != VK_SUCCESS)
	{
		return false;
	}

	//Now, get the swapchain images.
	uint32_t imageCount = 0;
	vkGetSwapchainImagesKHR(m_LogicalDevice, m_Swapchain, &imageCount, VK_NULL_HANDLE);

	m_SwapchainImages.resize(imageCount);
	vkGetSwapchainImagesKHR(m_LogicalDevice, m_Swapchain, &imageCount, m_SwapchainImages.data());

	m_SwapchainImageViews.resize(imageCount);

	//Now, create swapchain image views.

	for (uint32_t i = 0; i < imageCount; i++)
	{
		VkImageViewCreateInfo imageViewCreateInfo
		{
			.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
			.image = m_SwapchainImages[i],
			.viewType = VK_IMAGE_VIEW_TYPE_2D,
			.format = m_RequiredSwapchainFormat,
			.subresourceRange
			{
				.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
				.baseMipLevel = 0,
				.levelCount = 1,
				.baseArrayLayer = 0,
				.layerCount = 1
			}
		};

		if (vkCreateImageView(m_LogicalDevice, &imageViewCreateInfo, nullptr, &m_SwapchainImageViews[i]) != VK_SUCCESS)
		{
			ShowError(m_Window,std::format("Not able to create image view {0}", i));
			return false;
		}
	}

	//Now, create the render complete semaphores which are signals when the GPU has finished rendering and gives the presentation engine permission to show the image on the screen.
	m_RenderCompleteSemaphores.resize(m_SwapchainImages.size());

	int index = 0;
	for (VkSemaphore& semaphore : m_RenderCompleteSemaphores)
	{
		VkSemaphoreCreateInfo semaphoreCreateInfo
		{
			.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO
		};

		if (vkCreateSemaphore(m_LogicalDevice, &semaphoreCreateInfo, nullptr, &semaphore) != VK_SUCCESS)
		{
			ShowError(m_Window,std::format("Not able to create render complete semaphore {0}", index));
			return false;
		}
		index++;
	}


	//Now, we will create a depth/Z-buffer which will decide which object is near or far to the screen,
	//and will discard pixels for the object when that object is behind another object.
	VkImageCreateInfo depthImageCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
		.imageType = VK_IMAGE_TYPE_2D,
		.format = DepthFormat,
		.extent { .width = m_SwapchainWidth, .height = m_SwapchainHeight, .depth = 1},
		.mipLevels = 1,
		.arrayLayers = 1,
		.samples = VK_SAMPLE_COUNT_1_BIT,
		.tiling = VK_IMAGE_TILING_OPTIMAL,//This tells Vulkan to choose tiling optimal for the image.
		.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
		.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED
	};

	VmaAllocationCreateInfo allocInfo
	{
		.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT,//This tells VMA that we want memory dedicated specifically for the depth buffer and not the piece of larger allocation.
		.usage = VMA_MEMORY_USAGE_AUTO //This tell VMA to select best memory type for the depth buffer automatically.
	};

	if (vmaCreateImage(m_Allocator, &depthImageCreateInfo, &allocInfo, &m_DepthImage, &m_DepthImageAllocation, nullptr) != VK_SUCCESS)
	{
		ShowError(m_Window,"Unable to create depth image!!");
		return false;
	}

	//Here, just setting up depth buffer/image is not enough, we need to create image view for this.
	VkImageViewCreateInfo depthImageViewCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
		.image = m_DepthImage,
		.viewType = VK_IMAGE_VIEW_TYPE_2D,
		.format = DepthFormat,
		.subresourceRange { .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, .levelCount = 1, .layerCount = 1 }
	};

	if (vkCreateImageView(m_LogicalDevice, &depthImageViewCreateInfo, nullptr, &m_DepthImageView) != VK_SUCCESS)
	{
		ShowError(m_Window,"Unable to create depth image view!!");
		return false;
	}

	return true;
}

bool Application::CreateShaders()
{
	if (m_VertexShader = CreateShaderModule("world_render_shader.vert", shaderc_vertex_shader); m_VertexShader == VK_NULL_HANDLE)
	{
		ShowError(m_Window,"Vertex shader does not get created!!");
		return false;
	}

	if (m_FragmentShader = CreateShaderModule("world_render_shader.frag", shaderc_fragment_shader); m_FragmentShader == VK_NULL_HANDLE)
	{
		ShowError(m_Window,"Fragment shader does not get created!!");
		return false;
	}
	

	return true;
}

bool Application::CreateDescriptorSets()
{
	std::array<VkDescriptorPoolSize, 1> poolSize
	{
		VkDescriptorPoolSize
		{
			.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
			.descriptorCount = MaxTextures
		}
	};

	VkDescriptorPoolCreateInfo poolInfo
	{
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
		.flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT,
		.maxSets = 1,
		.poolSizeCount = poolSize.size(),
		.pPoolSizes = poolSize.data()
	};

	if (vkCreateDescriptorPool(m_LogicalDevice, &poolInfo, nullptr, &m_DescPool) != VK_SUCCESS)
	{
		ShowError(m_Window, "Unable to create descriptor pool!");
		return false;
	}

	std::array<VkDescriptorSetLayoutBinding, 1> bindings
	{
		VkDescriptorSetLayoutBinding
		{
			.binding = 0,
			.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
			.descriptorCount = MaxTextures,
			.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT
		}
	};

	std::array<VkDescriptorBindingFlags, 1> flags;
	flags[0] = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT;

	VkDescriptorSetLayoutBindingFlagsCreateInfo flagsInfo
	{
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO,
		.bindingCount = flags.size(),
		.pBindingFlags = flags.data()
	};

	VkDescriptorSetLayoutCreateInfo layoutCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
		.pNext = &flagsInfo,
		.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT,
		.bindingCount = bindings.size(),
		.pBindings = bindings.data()
	};

	if (vkCreateDescriptorSetLayout(m_LogicalDevice, &layoutCreateInfo, nullptr, &m_GlobalDescSetLayout) != VK_SUCCESS)
	{
		ShowError(m_Window, "Error while creating descriptor set layout");
		return false;
	}

	VkDescriptorSetAllocateInfo descSetAllocateInfo
	{
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
		.descriptorPool = m_DescPool,
		.descriptorSetCount = 1,
		.pSetLayouts = &m_GlobalDescSetLayout
	};

	if (vkAllocateDescriptorSets(m_LogicalDevice, &descSetAllocateInfo, &m_GlobalDescSet) != VK_SUCCESS)
	{
		ShowError(m_Window, "Unable to allocate descriptor set");
		return false;
	}


	return true;
}

VkShaderModule Application::CreateShaderModule(const std::string& fileName, shaderc_shader_kind kind) const
{
	std::string buildTypePath = "";
	#if !NDEBUG
		buildTypePath = "";
	#endif

    auto realPath = std::filesystem::current_path() / buildTypePath / "shaders" / fileName;
	const std::string realPathStr = realPath.string();
	const std::string src = ReadTextFile(realPathStr);
	if (src.empty())
	{
		ShowError(m_Window,std::format("Specified shader not found at file path {0} !", realPathStr));
		return VK_NULL_HANDLE;
	}

	std::cout << "Compiling shader " << realPathStr << std::endl;
	shaderc::Compiler compiler;
	shaderc::CompileOptions options;
	options.SetTargetEnvironment(shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_4);
	options.SetTargetSpirv(shaderc_spirv_version_1_6);
	options.SetOptimizationLevel(shaderc_optimization_level_performance);

	shaderc::CompilationResult result = compiler.CompileGlslToSpv(src, kind, fileName.c_str(), options);

	if (result.GetCompilationStatus() != shaderc_compilation_status_success)
	{
		std::cerr << "Shader compilation error: " << result.GetErrorMessage() << std::endl;
		return VK_NULL_HANDLE;
	}

	const size_t shaderSize = (result.cend() - result.cbegin()) * sizeof(uint32_t);

	VkShaderModuleCreateInfo shaderCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
		.codeSize = shaderSize,
		.pCode = result.cbegin()
	};

	VkShaderModule shaderModule = VK_NULL_HANDLE;
	if (vkCreateShaderModule(m_LogicalDevice, &shaderCreateInfo, nullptr, &shaderModule) != VK_SUCCESS)
	{
		ShowError(m_Window,std::format("Creation of shader module {0} failed!!", fileName));
		return VK_NULL_HANDLE;
	}

	std::cout << "Compilation successful." << std::endl;
	return shaderModule;
}

VkPipeline Application::CreateGraphicsPipeline()
{
	VkPushConstantRange pushConstantRange
	{
		.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
		.offset = 0,
		.size = sizeof(FrameConstants)
	};

	std::array<VkDescriptorSetLayout, 1> descSetLayouts
	{ 
		m_GlobalDescSetLayout
	};

	VkPipelineLayoutCreateInfo pipelineLayoutCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
		.setLayoutCount = descSetLayouts.size(),
		.pSetLayouts = descSetLayouts.data(),
		.pushConstantRangeCount = 1,
		.pPushConstantRanges = &pushConstantRange
	};

	if (vkCreatePipelineLayout(m_LogicalDevice, &pipelineLayoutCreateInfo, nullptr, &m_PipelineLayout) != VK_SUCCESS)
	{
		ShowError(m_Window, "Unable to create pipeline layout!!");
		return VK_NULL_HANDLE;
	}

	const char* entryPoint = "main";
	std::vector<VkPipelineShaderStageCreateInfo> shaderStages;

	shaderStages.push_back(
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
			.stage = VK_SHADER_STAGE_VERTEX_BIT,
			.module = m_VertexShader,
			.pName = entryPoint
		});

	shaderStages.push_back(
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
			.stage = VK_SHADER_STAGE_FRAGMENT_BIT,
			.module = m_FragmentShader,
			.pName = entryPoint
		});

	//vertex pulling
	VkPipelineVertexInputStateCreateInfo vertexInputInfo
	{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO
	};

	//input assembly: We will be drawing triangle lists.
	VkPipelineInputAssemblyStateCreateInfo inputAssemblyInfo
	{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
		.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST
	};

	VkPipelineDepthStencilStateCreateInfo depthStencilInfo
	{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
		.depthTestEnable = VK_TRUE,
		.depthWriteEnable = VK_TRUE,
		.depthCompareOp = VK_COMPARE_OP_LESS,
		.stencilTestEnable = VK_FALSE
	};

	VkPipelineViewportStateCreateInfo viewportInfo
	{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
		.viewportCount = 1,
		.pViewports = VK_NULL_HANDLE,
		.scissorCount = 1,
		.pScissors = VK_NULL_HANDLE
	};

	VkPipelineRasterizationStateCreateInfo rasterizationInfo
	{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
		.polygonMode = VK_POLYGON_MODE_FILL,
		.cullMode = VK_CULL_MODE_BACK_BIT,
		.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
		.lineWidth = 1.0f
	};


	//Here, we are not using multisampling for now.
	VkPipelineMultisampleStateCreateInfo multisampleInfo
	{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
		.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT
	};

	//We will disable alpha blending for now, still need attachment info and write mask.
	VkPipelineColorBlendAttachmentState attachState
	{
		.blendEnable = VK_FALSE,
		.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
						  VK_COLOR_COMPONENT_A_BIT
	};

	VkPipelineColorBlendStateCreateInfo blendInfo
	{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
		.attachmentCount = 1,
		.pAttachments = &attachState
	};

	std::vector<VkDynamicState> dynamicState
	{
		VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR
	};

	VkPipelineDynamicStateCreateInfo dynamicStateInfo
	{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
		.dynamicStateCount = static_cast<uint32_t>(dynamicState.size()),
		.pDynamicStates = dynamicState.data()
	};

	VkPipelineRenderingCreateInfo renderInfo
	{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
		.colorAttachmentCount = 1,
		.pColorAttachmentFormats = &m_RequiredSwapchainFormat,
		.depthAttachmentFormat = DepthFormat
	};

	VkGraphicsPipelineCreateInfo pipelineCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
		.pNext = &renderInfo,
		.stageCount = static_cast<uint32_t>(shaderStages.size()),
		.pStages = shaderStages.data(),
		.pVertexInputState = &vertexInputInfo,
		.pInputAssemblyState = &inputAssemblyInfo,
		.pViewportState = &viewportInfo,
		.pRasterizationState = &rasterizationInfo,
		.pMultisampleState = &multisampleInfo,
		.pDepthStencilState = &depthStencilInfo,
		.pColorBlendState = &blendInfo,
		.pDynamicState = &dynamicStateInfo,
		.layout = m_PipelineLayout,
		.renderPass = VK_NULL_HANDLE
	};

	VkPipeline pipeline;
	if (vkCreateGraphicsPipelines(m_LogicalDevice, nullptr, 1, &pipelineCreateInfo, nullptr, &pipeline) != VK_SUCCESS)
	{
		ShowError(m_Window, "Pipeline creation failed!!");
		return VK_NULL_HANDLE;
	}

	return pipeline;
}

bool Application::CreateSyncResources()
{
	VkSemaphoreTypeCreateInfo semaphoreTypeCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,
		.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE,
		.initialValue = MaxFramesInFlight
	};

	//Timeline semaphore creation.
	VkSemaphoreCreateInfo timelineSemaphoreCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
		.pNext = &semaphoreTypeCreateInfo
	};

	if (vkCreateSemaphore(m_LogicalDevice, &timelineSemaphoreCreateInfo, nullptr, &m_TimelineSemaphore) != VK_SUCCESS)
	{
		ShowError(m_Window, "Unable to create timeline semaphore");
		return false;
	}
	
	int i = 0;
	for (FrameResources& resources : m_FrameResources)
	{
		//Binary semaphore creation. This process is asynchronous.
		//Binary semaphores are needed because we need to acquire image per frame, which timeline semaphores can't do it.
		//Before drawing something, we need to make sure that we do have something to draw on.
		//We are talking about swapchain images.

		VkSemaphoreCreateInfo semaphoreCreateInfo
		{
			.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO
		};

		if (vkCreateSemaphore(m_LogicalDevice, &semaphoreCreateInfo, nullptr, &resources.ImageAcquiredSemaphore) != VK_SUCCESS)
		{
			ShowError(m_Window, std::format("Error creating the per-frame image-acquire semaphore at index {0}", i));
			return false;
		}
		i++;
	}
	return true;
}

bool Application::CreateCommandBuffers()
{
	VkCommandPoolCreateInfo transientCommandPoolInfo
	{
		.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
		.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
		.queueFamilyIndex = m_GraphicsQueueIndex
	};

	if (vkCreateCommandPool(m_LogicalDevice, &transientCommandPoolInfo, nullptr, &m_TransientCommandPool) != VK_SUCCESS)
	{
		ShowError(m_Window, "Unable to create transient command pool");
		return false;
	}

	int i = 0;
	for (FrameResources& resources : m_FrameResources)
	{

		//We will give each pool it's own pool, faster command buffer resets this way.
		VkCommandPoolCreateInfo commandPoolCreateInfo
		{
			.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
			.queueFamilyIndex = m_GraphicsQueueIndex
		};

		if (vkCreateCommandPool(m_LogicalDevice, &commandPoolCreateInfo, nullptr, &resources.CommandPool) != VK_SUCCESS)
		{
			ShowError(m_Window, std::format("Unable to create command pool at index {0}", i));
			return false;
		}

		VkCommandBufferAllocateInfo commandBufferAllocateInfo
		{
			.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
			.commandPool = resources.CommandPool,
			.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
			.commandBufferCount = 1
		};

		if (vkAllocateCommandBuffers(m_LogicalDevice, &commandBufferAllocateInfo, &resources.CommandBuffer) != VK_SUCCESS)
		{
			ShowError(m_Window, std::format("Unable to allocate command buffer at index {0}", i));
			return false;
		}
		i++;
	}

	
	return true;
}

bool Application::CreateIndirectDrawBuffers()
{
	for (FrameResources& resource: m_FrameResources)
	{
		const size_t indirectBuffByteSize = m_NodeWorld.GetMaxNodes() * sizeof(VkDrawIndexedIndirectCommand);

		resource.IndirectDrawBuffer = CreateBuffer( VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,
													indirectBuffByteSize,
													true,
													VMA_MEMORY_USAGE_AUTO);

		void* indirectBuffPtr = nullptr;
		if (vmaMapMemory(m_Allocator, resource.IndirectDrawBuffer.Allocation, &indirectBuffPtr) != VK_SUCCESS) 
		{
			ShowError(m_Window, "Unable to map indirect draw buffer");
			return false;
		}

		resource.IndirectDrawPtr = reinterpret_cast<VkDrawIndexedIndirectCommand*>(indirectBuffPtr);

		const size_t renderItemByteSize = m_NodeWorld.GetMaxNodes() * sizeof(RenderItem);
		resource.RenderItemBuffer = CreateBuffer(VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
			renderItemByteSize,
			true,
			VMA_MEMORY_USAGE_AUTO);

		void* renderItemBufferPtr = nullptr;
		if (vmaMapMemory(m_Allocator, resource.RenderItemBuffer.Allocation, &renderItemBufferPtr) != VK_SUCCESS)
		{
			ShowError(m_Window, "Unable to map render item buffer");
			return false;
		}

		resource.RenderItemPtr = reinterpret_cast<RenderItem*>(renderItemBufferPtr);
	}
	return true;
}

bool Application::CreateResourceBuffers()
{
	uint32_t i = 0;
	for (FrameResources& resource : m_FrameResources)
	{
		const size_t bufferSize = MaxLights * sizeof(Light);
		resource.LightBuffer = CreateBuffer(VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
			VK_BUFFER_USAGE_2_SHADER_DEVICE_ADDRESS_BIT,
			bufferSize,
			true,
			VMA_MEMORY_USAGE_AUTO);

		if (!resource.LightBuffer.Buffer)
		{
			ShowError(m_Window, std::format("Failed to create light buffer at index {0}", i));
		}
		i++;
	}
	return true;
}

VkCommandBuffer Application::StartTransientCommandBuffer()
{
	VkCommandBufferAllocateInfo commandAllocateInfo
	{
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
		.commandPool = m_TransientCommandPool,
		.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
		.commandBufferCount = 1
	};

	VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
	if (vkAllocateCommandBuffers(m_LogicalDevice, &commandAllocateInfo, &commandBuffer) != VK_SUCCESS)
	{
		ShowError(m_Window, "Unable to allocate command buffer");
		return VK_NULL_HANDLE;
	}

	VkCommandBufferBeginInfo commandBufferBeginInfo
	{
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
		.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
	};

	if (vkBeginCommandBuffer(commandBuffer, &commandBufferBeginInfo) != VK_SUCCESS)
	{
		ShowError(m_Window, "Unable to begin command buffer from transient command pool");
		vkFreeCommandBuffers(m_LogicalDevice, m_TransientCommandPool, 1, &commandBuffer);
		return VK_NULL_HANDLE;
	}

	return commandBuffer;
}

std::pair<uint32_t, GPUBuffer> Application::CreateImage(VkCommandBuffer commandBuffer, const Image& image)
{
	VkFormat imageFormat = (image.Usage == ImageUsage::SRGB) ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
	VkImageCreateInfo imageInfo
	{
		.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
		.imageType = VK_IMAGE_TYPE_2D,
		.format = imageFormat,
		.extent { .width = static_cast<uint32_t>(image.Width), .height = static_cast<uint32_t>(image.Height), .depth = 1},
		.mipLevels = 1,
		.arrayLayers = 1,
		.samples = VK_SAMPLE_COUNT_1_BIT,
		.tiling = VK_IMAGE_TILING_OPTIMAL,
		.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED
	};

	VmaAllocationCreateInfo allocInfo{ .usage = VMA_MEMORY_USAGE_AUTO };
	GPUImage &gpuImage = m_Images[image.GpuImageID - 1];
	if (vmaCreateImage(m_Allocator, &imageInfo, &allocInfo, &gpuImage.Image, &gpuImage.Allocation, nullptr) != VK_SUCCESS)
	{
		ShowError(m_Window, "Failed to create an image!!");
		return { 0, GPUBuffer{} };
	}

	VkImageViewCreateInfo imageViewCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
		.image = gpuImage.Image,
		.viewType = VK_IMAGE_VIEW_TYPE_2D,
		.format = imageFormat,
		.subresourceRange
		{
			.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
			.levelCount = 1,
			.layerCount = 1,
		}
	};

	if (vkCreateImageView(m_LogicalDevice, &imageViewCreateInfo, nullptr, &gpuImage.View) != VK_SUCCESS)
	{
		ShowError(m_Window, "Error while creating image view for an image");
		return { 0, GPUBuffer{} };
	}

	VkImageMemoryBarrier2 transferBarrier
	{
		.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
		//Since we are not waiting for any commands inside transient buffer,
		//we can set src stage mask and src access mask to none.
		.srcStageMask = VK_PIPELINE_STAGE_2_NONE,
		.srcAccessMask = VK_ACCESS_2_NONE,
		.dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
		.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
		//If we write the image with pre initialized layout, we would be
		//telling Vulkan that write data directly through the CPU,
		// But there are 2 issues:
		//1. In order for the CPU to actually write data and GPU to read it,
		//   it has to be written in the resizable BAR, for historic reasons,
		//   this region of memory is quite limited and should be reserved
		//   for smaller data beneath frequent updates by the CPU.
		//   Our models and textures don't need to be touched by the CPU,
		//   they are certainly not good candidates for this heap.
		//   Plus, it's not guaranteed that all systems will expose VRAM
		//   through resizable BAR.
		//2. In order for the CPU to write directly, the tiling should be
		//   set to Linear, not optimal. But we know that, optimal tiling
		//   is what the GPU prefer for sampling and Linear tiling will
		//   cripple performance of our GPU.
		.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
		.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
		.image = gpuImage.Image,
		.subresourceRange
		{
			.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
			.baseMipLevel = 0,
			.levelCount = 1,
			.baseArrayLayer = 0,
			.layerCount = 1
		}
	};

	VkDependencyInfo transferDepInfo
	{
		.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
		.imageMemoryBarrierCount = 1,
		.pImageMemoryBarriers = &transferBarrier
	};

	vkCmdPipelineBarrier2(commandBuffer, &transferDepInfo);

	const size_t byteSize = image.Width * image.Height * 4;
	GPUBuffer stageBuffer = CreateBuffer(VK_BUFFER_USAGE_TRANSFER_SRC_BIT, byteSize, true, VMA_MEMORY_USAGE_AUTO_PREFER_HOST);
	MapCopyBufferData(stageBuffer, 0, image.Data, byteSize);


	VkBufferImageCopy bufferImageCopy
	{
		.imageSubresource { .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1},
		.imageExtent { .width = static_cast<uint32_t>(image.Width), .height = static_cast<uint32_t>(image.Height), .depth = 1}
	};

	vkCmdCopyBufferToImage(commandBuffer, stageBuffer.Buffer, gpuImage.Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bufferImageCopy);

	VkImageMemoryBarrier2 shaderReadBarrier
	{
		.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
		.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
		.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
		.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
		.dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT,
		.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
		.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
		.image = gpuImage.Image,
		.subresourceRange
		{
			.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
			.baseMipLevel = 0,
			.levelCount = 1,
			.baseArrayLayer = 0,
			.layerCount = 1
		}
	};

	VkDependencyInfo shaderReadDepInfo
	{
		.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
		.imageMemoryBarrierCount = 1,
		.pImageMemoryBarriers = &shaderReadBarrier
	};

	vkCmdPipelineBarrier2(commandBuffer, &shaderReadDepInfo);

	const uint32_t imageID = m_Images.size();
	return { imageID, stageBuffer };
}

void Application::SubmitTransientCommandBuffer(VkCommandBuffer commandBuffer)
{
	vkEndCommandBuffer(commandBuffer);

	VkSubmitInfo submitInfo
	{
		.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
		.commandBufferCount = 1,
		.pCommandBuffers = &commandBuffer
	};

	vkQueueSubmit(m_GraphicsQueue, 1, &submitInfo, nullptr);
	//Below call is good for development, bad for production 
	vkQueueWaitIdle(m_GraphicsQueue);
	vkFreeCommandBuffers(m_LogicalDevice, m_TransientCommandPool, 1, &commandBuffer);
}

GPUBuffer Application::CreateBuffer(VkBufferUsageFlags usage, size_t byteSize, bool mappable, VmaMemoryUsage memoryUsage)
{
	VkBufferCreateInfo bufferInfo
	{
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size = byteSize,
		.usage = usage,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE
	};

	VmaAllocationCreateInfo allocationInfo
	{
		.flags = mappable ? VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT : 0u,
		.usage = memoryUsage
	};

	GPUBuffer buffer;
	if (vmaCreateBuffer(m_Allocator, &bufferInfo, &allocationInfo, &buffer.Buffer, &buffer.Allocation, nullptr) != VK_SUCCESS)
	{
		return GPUBuffer{};
	}

	if (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT)
	{
		VkBufferDeviceAddressInfo bufferDeviceAddressInfo
		{
			.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
			.buffer = buffer.Buffer
		};

		buffer.DeviceAddress = vkGetBufferDeviceAddress(m_LogicalDevice, &bufferDeviceAddressInfo);
	}
	return buffer;
}

void Application::MapCopyBufferData(const GPUBuffer& buffer, size_t bufferOffset, void* data, size_t byteSize)
{
	void* bufferPtr = nullptr;
	if (vmaMapMemory(m_Allocator, buffer.Allocation, &bufferPtr) != VK_SUCCESS)
	{
		ShowError(m_Window, "Unable to map buffer memory");
		return;
	}

	std::memcpy(static_cast<char*>(bufferPtr) + bufferOffset, data, byteSize);
	vmaUnmapMemory(m_Allocator, buffer.Allocation);
}

uint32_t Application::AddBuffer(GPUBuffer& buffer)
{
	m_Buffers.push_back(buffer);
	uint32_t bufferID = m_Buffers.size();
	return bufferID;
}

void Application::UpdateTextureDescriptors()
{
	std::vector<VkDescriptorImageInfo> imageDescriptors;
	imageDescriptors.reserve(m_Textures.size());

	for (const Texture &texture: m_Textures)
	{
		GPUImage& gpuImage = m_Images[texture.ImageID - 1];
		assert(gpuImage.Image != VK_NULL_HANDLE && gpuImage.View != VK_NULL_HANDLE && "Invalid GPU Image Handles");
		imageDescriptors.push_back(
			{
				.sampler = m_Samplers[texture.SamplerID - 1],
				.imageView = m_Images[texture.ImageID - 1].View,
				.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
			});
	}

	VkWriteDescriptorSet descSetWrite
	{
		.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
		.dstSet = m_GlobalDescSet,
		.dstBinding = 0,
		.dstArrayElement = 0,
		.descriptorCount = static_cast<uint32_t>(imageDescriptors.size()),
		.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
		.pImageInfo = imageDescriptors.data()
	};

	vkUpdateDescriptorSets(m_LogicalDevice, 1, &descSetWrite, 0, VK_NULL_HANDLE);
}

void Application::LoadGLTF(const std::string& fileFolder, const std::string& fileName)
{
	std::filesystem::path folderPath = std::filesystem::current_path();
#if NDEBUG
	folderPath = folderPath / "" / "models";
#else
	folderPath = folderPath / "" / "models";
#endif
	auto fileFolderCStr = fileFolder.c_str();
	auto fileNameCStr = fileName.c_str();

	std::filesystem::path modelFolderPath = (fileFolder.size() > 0) ? folderPath / fileFolderCStr : folderPath;
	std::filesystem::path modelFilePath = modelFolderPath / fileNameCStr;

	if (!std::filesystem::exists(modelFilePath.string()))
	{
		std::printf("3D Model named '%s' doesn't exist.", fileNameCStr);
		return;
	}
	auto modelFilePathStr = modelFilePath.string();
	auto modelFilePathCStr = modelFilePathStr.c_str();
	std::printf("Loading GLTF %s \n", modelFilePathCStr);



	tg3_model model;
	tg3_parse_options options;
	tg3_error_stack errors;

	tg3_parse_options_init(&options);
	tg3_error_stack_init(&errors);

	tg3_error_code parseResult = tg3_parse_file(&model, 
												&errors, 
												modelFilePathCStr, 
												modelFilePathStr.size(), 
												&options);

	if (parseResult != TG3_OK)
	{
		std::printf("Error parsing GLTF file, errors:\n");
		for (int i = 0; i < errors.count; i++)
		{
			std::printf("%s \n", errors.entries[i].message);
		}

		tg3_error_stack_free(&errors);
		return;
	}

	tg3_error_stack_free(&errors);

	std::vector<uint32_t> samplerIDs = LoadSamplers(model);
	std::vector<Image> images(model.images_count);
	std::vector<uint32_t> materialIDs = LoadMaterials(model, samplerIDs, images);

	std::filesystem::path imagesDirPath = modelFolderPath;

	LoadImages(model, images, imagesDirPath);

	UploadImages(images);

	for (const Image& image : images)
	{
		if (image.Data)
		{
			stbi_image_free(image.Data);
		}
	}

	std::vector<uint32_t> meshIDs = LoadModels(model, materialIDs);
	
	const tg3_scene* scene = &model.scenes[model.default_scene != -1 ? model.default_scene : 0];

	for (int i = 0; i < scene->nodes_count; i++)
	{
		uint32_t nodeID = ImportNode(m_NodeWorld, model, scene->nodes[i], 0, m_LastRootNodeID, meshIDs);
		if (!m_RootNodeID)
		{
			m_RootNodeID = nodeID;
			m_LastRootNodeID = nodeID;
		}
		else
		{
			m_LastRootNodeID = nodeID;
		}
	}

	tg3_model_free(&model);
	std::printf("Loading GLTF successful.\n\n");
}


void Application::LoadImages(tg3_model model, std::vector<Image>& images, std::filesystem::path imagesDirPath)
{
	
	for (int i = 0; i < model.images_count; i++)
	{
		Image& image = images[i];
		if (image.Usage != ImageUsage::Unknown)
		{
			std::filesystem::path imagePath = imagesDirPath / model.images[i].uri.data;
			std::printf("Loading image %d / %d : %s  \n", i + 1, model.images_count, model.images[i].uri.data);

			image.Data = stbi_load(imagePath.string().c_str(), &image.Width, &image.Height, &image.Channels, 4);
			image.SourcePath = imagePath.string();

			if (!image.Data)
			{
				ShowError(m_Window, std::format("Error while loading image : {}\n", imagePath.string()));
			}
		}
		else
		{
			std::printf("Skipping image %d / %d : %s \n", i + 1, model.images_count, model.images[i].uri.data);
		}
		
	}
}

void Application::UploadImages(const std::vector<Image>& images)
{
	VkCommandBuffer commandBuffer = StartTransientCommandBuffer();
	std::vector<GPUBuffer> stagingBuffers;
	stagingBuffers.reserve(images.size());

	for (int i = 0; i < images.size(); i++)
	{
		const Image& image = images[i];
		if (image.Data && image.Usage != ImageUsage::Unknown)
		{
			auto [imageID, stagingTextureBuffer] = CreateImage(commandBuffer, image);
			stagingBuffers.push_back(stagingTextureBuffer);
		}
	}

	SubmitTransientCommandBuffer(commandBuffer);

	for (GPUBuffer& stagingBuffer : stagingBuffers)
	{
		vmaDestroyBuffer(m_Allocator, stagingBuffer.Buffer, stagingBuffer.Allocation);
	}
}

std::vector<uint32_t> Application::LoadSamplers(const tg3_model &model)
{
														   /*
															 Vulkan Equivalent of the filter
															 The mipmap level that we want to use
															 Maximum mip/blending level
														   */
	static const std::unordered_map<int32_t, std::tuple<VkFilter, VkSamplerMipmapMode, float>> filterMap
	{
		{TG3_TEXTURE_FILTER_NEAREST, {VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_NEAREST, 0.25f}},
		{TG3_TEXTURE_FILTER_LINEAR, {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR, 0.25f}},
		{TG3_TEXTURE_FILTER_LINEAR_MIPMAP_LINEAR, { VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR, VK_LOD_CLAMP_NONE}},
		{TG3_TEXTURE_FILTER_LINEAR_MIPMAP_NEAREST, {VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_LOD_CLAMP_NONE}},
		{TG3_TEXTURE_FILTER_NEAREST_MIPMAP_LINEAR, {VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_LINEAR, VK_LOD_CLAMP_NONE}},
		{TG3_TEXTURE_FILTER_LINEAR_MIPMAP_NEAREST, {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_LOD_CLAMP_NONE}}
	};

	static const std::unordered_map<int32_t, VkSamplerAddressMode> wrapMap
	{
		{TG3_TEXTURE_WRAP_REPEAT, VK_SAMPLER_ADDRESS_MODE_REPEAT},
		{TG3_TEXTURE_WRAP_CLAMP_TO_EDGE, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE},
		{TG3_TEXTURE_WRAP_MIRRORED_REPEAT, VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT}
	};

	std::vector<uint32_t> samplerIDs(model.samplers_count);
	for (int i = 0; i < model.samplers_count; i++)
	{
		const tg3_sampler& tg3Sampler = model.samplers[i];
		
		


		VkSamplerCreateInfo samplerInfo
		{
			.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
			.magFilter = (tg3Sampler.mag_filter == -1) ? VK_FILTER_LINEAR : std::get<0>(filterMap.at(tg3Sampler.mag_filter)),
			.minFilter = (tg3Sampler.min_filter == -1) ? VK_FILTER_LINEAR : std::get<0>(filterMap.at(tg3Sampler.min_filter)),
			.mipmapMode = (tg3Sampler.min_filter == -1) ? VK_SAMPLER_MIPMAP_MODE_LINEAR : std::get<1>(filterMap.at(tg3Sampler.min_filter)),
			.addressModeU = (tg3Sampler.wrap_s == -1) ? VK_SAMPLER_ADDRESS_MODE_REPEAT : wrapMap.at(tg3Sampler.wrap_s),
			.addressModeV = (tg3Sampler.wrap_t == -1) ? VK_SAMPLER_ADDRESS_MODE_REPEAT : wrapMap.at(tg3Sampler.wrap_t),
			.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
			.compareEnable = VK_FALSE,
			.minLod = 0.0f,
			.maxLod = (tg3Sampler.min_filter == -1) ? VK_LOD_CLAMP_NONE : std::get<2>(filterMap.at(tg3Sampler.min_filter))
		};
		

		VkSampler sampler = VK_NULL_HANDLE;
		if (vkCreateSampler(m_LogicalDevice, &samplerInfo, nullptr, &sampler) != VK_SUCCESS)
		{
			ShowError(m_Window, "Unable to create texture sampler");
			samplerIDs[i] = m_Textures[i].SamplerID;
		}
		else
		{
			m_Samplers.push_back(sampler);
			samplerIDs[i] = m_Samplers.size();
		}

	}
	return samplerIDs;
}

std::vector<uint32_t> Application::LoadTextures(const tg3_model& model, const std::vector<uint32_t>& imageIDs, const std::vector<uint32_t>& samplerIDs)
{
	assert(m_Textures.size() + model.textures_count <= MaxTextures && "Exceeding max texture count");
	std::vector<uint32_t> textureIDs(model.textures_count);
	for (int i = 0; i < model.textures_count; i++)
	{
		const tg3_texture& texture = model.textures[i];
		m_Textures.push_back(Texture
							 {
								.ImageID = imageIDs[(texture.source != -1) ? texture.source : 0],
								.SamplerID = samplerIDs[(texture.sampler != -1) ? texture.sampler : 0]
							 });
		textureIDs[i] = m_Textures.size();
	}

	return textureIDs;
}

std::vector<uint32_t> Application::LoadMaterials(const tg3_model& model, const std::vector<uint32_t>& samplerIDs, std::vector<Image>& images)
{
	std::vector<uint32_t> materialIDs(model.materials_count);
	for (int i = 0; i < model.materials_count; i++)
	{
		const tg3_material* material = &model.materials[i];
		Material mat;
		mat.BaseColor = glm::vec4(material->pbr_metallic_roughness.base_color_factor[0],
			material->pbr_metallic_roughness.base_color_factor[1],
			material->pbr_metallic_roughness.base_color_factor[2],
			material->pbr_metallic_roughness.base_color_factor[3]);

		mat.Roughness = material->pbr_metallic_roughness.roughness_factor;

		const auto processTexture = [this, &images, &samplerIDs](const tg3_texture& tex, ImageUsage imageUsage)
			{
				assert(m_Textures.size() < MaxTextures && "Exceeding max texture count");

				Image& image = images[tex.source];
				image.Usage = imageUsage;

				if (!image.GpuImageID)
				{
					image.GpuImageID = NextGPUImage();
				}

				uint32_t textureIndex = m_Textures.size();
				m_Textures.push_back(Texture
					{
						.Name = tex.name.data != nullptr ? tex.name.data : "",
						.ImageID = image.GpuImageID,
						.SamplerID = samplerIDs[tex.sampler]
					});

				return textureIndex;
			};

		
		if (material->pbr_metallic_roughness.base_color_texture.index != -1)
		{
			const tg3_texture& tex = model.textures[material->pbr_metallic_roughness.base_color_texture.index];
			mat.BaseColorTextureIndex = processTexture(tex, ImageUsage::SRGB);
		}

		if (material->pbr_metallic_roughness.metallic_roughness_texture.index != -1)
		{
			const tg3_texture& tex = model.textures[material->pbr_metallic_roughness.metallic_roughness_texture.index];
			mat.MetallicRoughnessTextureIndex = processTexture(tex, ImageUsage::NonColor);
		}

		m_Materials.push_back(mat);

		materialIDs[i] = m_Materials.size();
	}

	return materialIDs;
}

std::vector<uint32_t> Application::LoadModels(const tg3_model& model, const std::vector<uint32_t> materialIDs)
{
	std::vector<uint32_t> meshIDs(model.meshes_count);

	for (int i = 0; i < model.meshes_count; i++)
	{
		Mesh mesh;
		const tg3_mesh* tg3Mesh = &model.meshes[i];
		mesh.Name = tg3Mesh->name.data != nullptr ? tg3Mesh->name.data : "No Name";

		auto writeAttribute = [this, &model]<typename T>(T Vertex:: * member, const tg3_str_int_pair * attr)
		{
			const tg3_accessor* accessor = &model.accessors[attr->value];
			const tg3_buffer_view* bufferView = &model.buffer_views[accessor->buffer_view];
			const tg3_buffer* buffer = &model.buffers[bufferView->buffer];
			const size_t bufferOffset = bufferView->byte_offset + accessor->byte_offset;
			
			const size_t stride = bufferView->byte_stride != 0 ? bufferView->byte_stride : sizeof(T);

			for (uint64_t index = 0; index < accessor->count; index++)
			{
				const size_t elementOffset = bufferOffset + index * stride;
				const float* data = reinterpret_cast<const float*>(buffer->data.data + elementOffset);

				if constexpr (std::is_same <T, glm::vec3>())
				{
					m_Vertices[m_VertOffset + index].*member = glm::vec3(data[0], data[1], data[2]);
				}
				else if constexpr (std::is_same <T, glm::vec2>())
				{
					m_Vertices[m_VertOffset + index].*member = glm::vec2(data[0], data[1]);
				}
			}
		};

		mesh.SubMeshes.resize(tg3Mesh->primitives_count);
		for (int subMeshIndex = 0; subMeshIndex < tg3Mesh->primitives_count; subMeshIndex++)
		{
			const tg3_primitive* primitive = &tg3Mesh->primitives[subMeshIndex];
			mesh.SubMeshes[subMeshIndex].MaterialID = materialIDs[primitive->material];
			mesh.SubMeshes[subMeshIndex].VertexStart = m_VertOffset;

			for (int attributeIndex = 0; attributeIndex < primitive->attributes_count; attributeIndex++)
			{
				const tg3_str_int_pair* attribute = &primitive->attributes[attributeIndex];
				const char* attributeName = attribute->key.data;
				if (strcmp(attributeName, "POSITION") == 0)
				{
					const tg3_accessor* accessor = &model.accessors[attribute->value];
					assert(accessor->type == TG3_TYPE_VEC3 && accessor->component_type == TG3_COMPONENT_TYPE_FLOAT);
					assert(m_VertOffset + accessor->count <= m_Vertices.size() && "Not Enough Space to load vertices");

					mesh.SubMeshes[subMeshIndex].VertexCount = accessor->count;
					writeAttribute(&Vertex::Position, attribute);
				}
				else if (strcmp(attributeName, "NORMAL") == 0)
				{
					const tg3_accessor* accessor = &model.accessors[attribute->value];
					assert(accessor->type == TG3_TYPE_VEC3 && accessor->component_type == TG3_COMPONENT_TYPE_FLOAT);
					writeAttribute(&Vertex::Normal, attribute);
				}
				else if (strcmp(attributeName, "COLOR_0") == 0)
				{
					const tg3_accessor* accessor = &model.accessors[attribute->value];
					assert(accessor->type == TG3_TYPE_VEC3 || accessor->type == TG3_TYPE_VEC4);
					assert(accessor->component_type == TG3_COMPONENT_TYPE_FLOAT);
					writeAttribute(&Vertex::Color, attribute);
				}
				else if (strcmp(attributeName, "TEXCOORD_0") == 0)
				{
					const tg3_accessor* accessor = &model.accessors[attribute->value];
					assert(accessor->type == TG3_TYPE_VEC2 && accessor->component_type == TG3_COMPONENT_TYPE_FLOAT);
					writeAttribute(&Vertex::UV, attribute);
				}
			}
			m_VertOffset += mesh.SubMeshes[subMeshIndex].VertexCount;

			if (primitive->indices != -1)
			{
				const tg3_accessor* accessor = &model.accessors[primitive->indices];
				const tg3_buffer_view* bufferView = &model.buffer_views[accessor->buffer_view];
				const tg3_buffer* buffer = &model.buffers[bufferView->buffer];
				assert(m_IndexOffset + accessor->count <= m_Indices.size() && "Not enough space for indices");

				mesh.SubMeshes[subMeshIndex].IndexStart = m_IndexOffset;
				mesh.SubMeshes[subMeshIndex].IndexCount = accessor->count;

				if (accessor->component_type == TG3_COMPONENT_TYPE_UNSIGNED_INT)
				{
					const uint32_t* bufferData = reinterpret_cast<const uint32_t*>(buffer->data.data + 
																				   bufferView->byte_offset + 
																				   accessor->byte_offset);

					memcpy(&m_Indices[m_IndexOffset], bufferData, accessor->count * sizeof(uint32_t));
				}
				else if (accessor->component_type == TG3_COMPONENT_TYPE_UNSIGNED_SHORT)
				{
					const uint16_t* bufferData = reinterpret_cast<const uint16_t*>(buffer->data.data +
																				   bufferView->byte_offset +
																				   accessor->byte_offset);

					for (uint64_t index = 0; index < accessor->count; index++)
					{
						m_Indices[m_IndexOffset + index] = static_cast<uint32_t>(bufferData[index]);
					}
				}

				m_IndexOffset += mesh.SubMeshes[subMeshIndex].IndexCount;
			}
		}

		m_Meshes.push_back(std::move(mesh));
		meshIDs[i] = m_Meshes.size();
	}
	return meshIDs;
}

uint32_t Application::NextGPUImage()
{
	m_Images.push_back(GPUImage{});
	return static_cast<uint32_t>(m_Images.size());
}

uint32_t Application::ImportNode(NodeWorld& nodeWorld, const tg3_model& model, int32_t nodeIndex, uint32_t parentID, uint32_t previousSiblingID, std::vector<uint32_t>& meshIDs)
{
	const tg3_node& tg3Node = model.nodes[nodeIndex];

	auto [node, nodeID] = nodeWorld.CreateNode();
	node.ParentID = parentID;

	if (tg3Node.has_matrix)
	{
		glm::mat4 transform(1);
		float* transformPtr = glm::value_ptr(transform);
		for (int i = 0; i < 16; i++)
		{
			transformPtr[i] = static_cast<float>(tg3Node.matrix[i]);
		}
		node.SetTransform(transform);
	}
	else
	{
		glm::vec3 translation(tg3Node.translation[0], tg3Node.translation[1], tg3Node.translation[2]);
		glm::quat rotation(tg3Node.rotation[3], tg3Node.rotation[0], tg3Node.rotation[1], tg3Node.rotation[2]);
		glm::vec3 scale(tg3Node.scale[0], tg3Node.scale[1], tg3Node.scale[2]);

		node.SetTranslation(translation);
		node.SetRotation(rotation);
		node.SetScale(scale);
	}

	if (tg3Node.mesh != -1)
	{
		node.MeshID = meshIDs[tg3Node.mesh];
	}

	if (previousSiblingID > 0)
	{
		nodeWorld.GetNode(previousSiblingID).NextSiblingID = nodeID;
	}

	uint32_t lastChildID = 0;
	for (int i = 0; i < tg3Node.children_count; i++)
	{
		int32_t childIndex = tg3Node.children[i];
		lastChildID = ImportNode(nodeWorld, model, childIndex, nodeID, lastChildID, meshIDs);

		if (!node.FirstChildID)
		{
			node.FirstChildID = lastChildID;
		}
	}
	return nodeID;
}