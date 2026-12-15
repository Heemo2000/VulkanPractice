#include "ParticleSystemTest.h"
#include <SDL3/SDL.h>
#include <iostream>
#include <format>
#include <unordered_map>
#include <cstdio>
#include "Utils.h"
#include <stb_image/stb_image.h>
#include <glm/gtc/type_ptr.hpp>

ParticleSystemTest::ParticleSystemTest(uint32_t width, uint32_t height) : m_Width(width), m_Height(height)
{
}

bool ParticleSystemTest::Initialize()
{

	if (!CreateWindow())
	{
		ShowError(m_Window, "Failed to initialize a window!!");
		return false;
	}

	m_Camera = new Camera(glm::vec3(0.0f, 0.0f, 70.0f), 60.0f, 0.01f, 3000.0f);
	m_Camera->GetProjectionMatrix();
	m_Camera->GetViewMatrix();

	Light directionalLight;
	directionalLight.Type = LightType::Directional;
	directionalLight.Position = glm::vec3(0.0f);
	directionalLight.Color = glm::vec3(1.0f);
	directionalLight.Intensity = 1000.0f;
	directionalLight.IntensityFactor = 0.3f;
	directionalLight.Direction = glm::vec3(0.0f, -1.0f, -1.0f);

	Light spotLight;
	spotLight.Type = LightType::Spot;
	spotLight.Position = glm::vec3(-5.0f, -1.0f, 0.0f);
	spotLight.Direction = glm::vec3(0.0f, -1.0f, 0.0f);
	spotLight.Color = glm::vec3(1.0f, 1.0f, 1.0f);
	spotLight.Intensity = 10000.0f;
	spotLight.InnerConeAngle = 0.0f;
	spotLight.OuterConeAngle = glm::radians(75.0f);

	m_Lights.push_back(directionalLight);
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

	m_ParticleSystemData.Looping = true;
	m_ParticleSystemData.MinParticleDuration = 1.0f;
	m_ParticleSystemData.MaxParticleDuration = 2.0f;
	m_ParticleSystemData.MinParticleSpeed = 20.0f;
	m_ParticleSystemData.MaxParticleSpeed = 30.0f;
	m_ParticleSystemData.Mesh = ParticleMeshData::Sphere();


	m_ParticleSystem = ParticleSystem(glm::vec3(0.0f, 0.0f, 0.0f),
		glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
		glm::vec3(1.0f, 1.0f, 1.0f),
		m_ParticleSystemData);


	if (!CreateInstance())
	{
		ShowError(m_Window, "Error while creating an instance!!");
		return false;
	}

	if (!CreateSurface())
	{
		ShowError(m_Window, "Failed to create a surface!!");
		return false;
	}

	if (m_PhysicalDevice = FindPhysicalDevice(); m_PhysicalDevice == VK_NULL_HANDLE)
	{
		ShowError(m_Window, "Failed to find physical device");
		return false;
	}

	VkPhysicalDeviceProperties deviceProp{};
	vkGetPhysicalDeviceProperties(m_PhysicalDevice, &deviceProp);

	std::cout << "GPU we are using: " << deviceProp.deviceName << std::endl;
	std::cout << "Max Push Constants Size: " << deviceProp.limits.maxPushConstantsSize << std::endl;

	if (!FindGraphicsQueueIndex())
	{
		ShowError(m_Window, "Failed to get graphics queue index!!");
		return false;
	}

	std::cout << "Graphics Queue Index: " << m_GraphicsQueueIndex << std::endl;

	if (!CreateLogicalDevice(m_PhysicalDevice))
	{
		ShowError(m_Window, "Couldn't create a logical device for selected GPU!!");
		return false;
	}

	if (!InitializeVMA())
	{
		ShowError(m_Window, "Failed to initialize VMA!!");
		return false;
	}

	if (!CreateSwapchain(m_Width, m_Height))
	{
		ShowError(m_Window, "Couldn't create a swapchain!!");
		return false;
	}

	if (!CreateShaders())
	{
		ShowError(m_Window, "Failed to create shaders!!");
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

	if (!CreateVertexAndIndexBuffers())
	{
		ShowError(m_Window, "Unable to create vertex and index buffers");
		return false;
	}

	if (!CreateCommonResources())
	{
		ShowError(m_Window, "Unable to create common resources");
		return false;
	}

	if (!CreateResourceBuffers())
	{
		ShowError(m_Window, "Unable to create resource buffers");
		return false;
	}

	if (!CreateMaterialBuffers())
	{
		ShowError(m_Window, "Unable to create material buffers");
		return false;
	}


	return true;
}


void ParticleSystemTest::Run()
{
	m_Running = true;

	m_Camera->SetAspectRatio(static_cast<float>(m_Width) / static_cast<float>(m_Height));

	m_LightsSorted.resize(m_Lights.size());

	m_Lights[m_SpotLightIndex].Position = m_Camera->GetTranslation();
	m_Lights[m_SpotLightIndex].Direction = m_Camera->GetForward();

	m_ParticleSystem.Start();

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

			m_Lights[m_SpotLightIndex].Position = m_Camera->GetTranslation();
			m_Lights[m_SpotLightIndex].Direction = m_Camera->GetForward();
		}

		m_ParticleSystem.Update(deltaTime);
		Render();
	}

	
}

void ParticleSystemTest::Shutdown()
{
	m_ParticleSystem.Stop();

	if (m_LogicalDevice != VK_NULL_HANDLE)
	{
		vkDeviceWaitIdle(m_LogicalDevice);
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

	if (m_GlobalDescSetLayout != VK_NULL_HANDLE)
	{
		vkDestroyDescriptorSetLayout(m_LogicalDevice, m_GlobalDescSetLayout, nullptr);
	}

	if (m_DescPool != VK_NULL_HANDLE)
	{
		vkDestroyDescriptorPool(m_LogicalDevice, m_DescPool, nullptr);
	}

	for (ParticleSystemFrameResources& resources : m_FrameResources)
	{
		vkDestroyCommandPool(m_LogicalDevice, resources.CommandPool, nullptr);
		vkDestroySemaphore(m_LogicalDevice, resources.ImageAcquiredSemaphore, nullptr);

		vmaUnmapMemory(m_Allocator, resources.IndirectDrawBuffer.Allocation);
		vkDestroyBuffer(m_LogicalDevice, resources.IndirectDrawBuffer.Buffer, nullptr);
		vmaFreeMemory(m_Allocator, resources.IndirectDrawBuffer.Allocation);


		vmaUnmapMemory(m_Allocator, resources.RenderItemBuffer.Allocation);
		vkDestroyBuffer(m_LogicalDevice, resources.RenderItemBuffer.Buffer, nullptr);
		vmaFreeMemory(m_Allocator, resources.RenderItemBuffer.Allocation);

		vkDestroyBuffer(m_LogicalDevice, resources.VertexBuffer.Buffer, nullptr);
		vmaFreeMemory(m_Allocator, resources.VertexBuffer.Allocation);

		vkDestroyBuffer(m_LogicalDevice, resources.IndexBuffer.Buffer, nullptr);
		vmaFreeMemory(m_Allocator, resources.IndexBuffer.Allocation);

		vkDestroyBuffer(m_LogicalDevice, resources.LightBuffer.Buffer, nullptr);
		vmaFreeMemory(m_Allocator, resources.LightBuffer.Allocation);
		
		vkDestroyBuffer(m_LogicalDevice, resources.MaterialBuffer.Buffer, nullptr);
		vmaFreeMemory(m_Allocator, resources.MaterialBuffer.Allocation);
		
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

VkBool32 ParticleSystemTest::DebugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity, VkDebugUtilsMessageTypeFlagsEXT messageType, const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserData)
{
	if (messageSeverity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
	{
		std::cout << std::endl;
		std::cout << "Validation: " << pCallbackData->pMessage << std::endl;
		std::cout << std::endl;
	}
	return VK_FALSE;
}


void ParticleSystemTest::Render()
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
	ParticleSystemFrameResources& resource = m_FrameResources[frameResultIndex];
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

	//Record vertices and indices here.

	m_Vertices.clear();
	m_Indices.clear();

	uint32_t drawIndex = 0;
	int32_t vertexOffset = 0;
	uint32_t indexOffset = 0;
	std::vector<Particle> particles = m_ParticleSystem.GetParticles();
	ParticleMeshData particleMeshData = m_ParticleSystem.GetData().Mesh;
	
	for (Particle& particle : particles)
	{
		for (const Vertex& vertex : particleMeshData.Vertices)
		{
			m_Vertices.push_back(vertex);
		}

		for (const uint32_t& index : particleMeshData.Indices)
		{
			m_Indices.push_back(index);
		}
	}

	for (Particle& particle : particles)
	{
		glm::mat4 transformMat = particle.GetTransformMat();
		resource.IndirectDrawPtr[drawIndex] = VkDrawIndexedIndirectCommand
		{
			.indexCount = static_cast<uint32_t>(particleMeshData.Indices.size()),
			.instanceCount = 1,
			.firstIndex = indexOffset,
			.vertexOffset = vertexOffset,
			.firstInstance = drawIndex
		};

		resource.RenderItemPtr[drawIndex] = RenderItem
		{
			.WVP = viewProjMat * transformMat,
			.WorldMatrix = transformMat,
			.MaterialIndex = m_PSDefaultMaterialID - 1
		};
		drawIndex++;
		indexOffset += static_cast<uint32_t>(particleMeshData.Indices.size());
		vertexOffset += static_cast<uint32_t>(particleMeshData.Vertices.size());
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
			.extent {.width = m_SwapchainWidth, .height = m_SwapchainHeight }
		},
		.layerCount = 1,
		.colorAttachmentCount = 1,
		.pColorAttachments = &colorAttachInfo,
		.pDepthAttachment = &depthAttachInfo
	};

	vkCmdBindDescriptorSets(resource.CommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
		m_PipelineLayout, 0, 1, &m_GlobalDescSet, 0, nullptr);

	ParticleSystemFrameConstants frameConstants;
	GPUBuffer& vertexBuffer = resource.VertexBuffer;
	

	frameConstants.VertexBufferAddress = vertexBuffer.DeviceAddress;
	frameConstants.RenderItemsAddress = resource.RenderItemBuffer.DeviceAddress;
	frameConstants.MaterialBufferAddress = resource.MaterialBuffer.DeviceAddress;
	frameConstants.LightBufferAddress = resource.LightBuffer.DeviceAddress;

	frameConstants.CamPosition = m_Camera->GetTranslation();

	frameConstants.NumDirLights = m_NumDirLights;
	frameConstants.NumPointLights = m_NumPointLights;
	frameConstants.NumSpotLights = m_NumSpotLights;



	vkCmdPushConstants(resource.CommandBuffer, m_PipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
		0, sizeof(ParticleSystemFrameConstants), &frameConstants);

	VkDeviceSize vertexBufferOffset = 0;
	vkCmdBindVertexBuffers(resource.CommandBuffer, 0, 1, &vertexBuffer.Buffer, &vertexBufferOffset);
	
	MapCopyBufferData(resource.VertexBuffer, 0, m_Vertices.data(), m_Vertices.size() * sizeof(Vertex));
	

	GPUBuffer& indexBuffer = resource.IndexBuffer;
	vkCmdBindIndexBuffer(resource.CommandBuffer, indexBuffer.Buffer, 0, VK_INDEX_TYPE_UINT32);

	MapCopyBufferData(resource.IndexBuffer, 0, m_Indices.data(), m_Indices.size() * sizeof(uint32_t));


	GPUBuffer& materialBuffer = resource.MaterialBuffer;
	MapCopyBufferData(resource.MaterialBuffer, 0, m_Materials.data(), m_Materials.size() * sizeof(Material));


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

void ParticleSystemTest::DestroySwapchain()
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

bool ParticleSystemTest::CreateWindow()
{
	//First, we initialize SDL with video support.
	if (!SDL_Init(SDL_INIT_VIDEO))
	{
		ShowError(m_Window, "Failed to initialize SDL!!");
		return false;
	}

	//Then, create a window with Vulkan support.
	m_Window = SDL_CreateWindow("GLTF Model loading", m_Width, m_Height, SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN);
	if (m_Window == nullptr)
	{
		ShowError(m_Window, "Can't create a window!!");
		return false;
	}
	return true;
}

bool ParticleSystemTest::CreateInstance()
{
	//First initialize the Volk Library.
	if (volkInitialize() != VK_SUCCESS)
	{
		ShowError(m_Window, "Failed to initialize Vulkan!!");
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
		ShowError(m_Window, "Failed to create an instance!!");
		return false;
	}

	//This call loads all required global and instance-level functions for Vulkan instance.
	//If we don't call this, then any subsequent call to Vulkan would result in failure.
	volkLoadInstance(m_Instance);

	return true;
}

bool ParticleSystemTest::CreateSurface()
{
	if (!SDL_Vulkan_CreateSurface(m_Window, m_Instance, nullptr, &m_Surface))
	{
		return false;
	}
	return true;
}

VkPhysicalDevice ParticleSystemTest::FindPhysicalDevice()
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

bool ParticleSystemTest::FindGraphicsQueueIndex()
{
	uint32_t queueFamilyPropertyCount = 0;
	vkGetPhysicalDeviceQueueFamilyProperties2(m_PhysicalDevice, &queueFamilyPropertyCount, VK_NULL_HANDLE);

	std::vector<VkQueueFamilyProperties2> queueFamilyProperties(queueFamilyPropertyCount, { VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2 });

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

bool ParticleSystemTest::CreateLogicalDevice(VkPhysicalDevice physicalDevice)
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
			ShowError(m_Window, "Your GPU doesn't support dynamic rendering");
		}

		if (!vk13Features.synchronization2)
		{
			ShowError(m_Window, "Your GPU doesn't support Synchronization2");
		}

		if (!vk12Features.timelineSemaphore)
		{
			ShowError(m_Window, "Your GPU doesn't support Timeline Semaphores");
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
		ShowError(m_Window, "Couldn't get the graphics queue");
		return false;
	}

	return true;
}

bool ParticleSystemTest::InitializeVMA()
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
		ShowError(m_Window, "Could not create VMA allocator!!");
		return false;
	}
	return true;
}

bool ParticleSystemTest::CreateSwapchain(uint32_t width, uint32_t height)
{
	m_SwapchainWidth = width;
	m_SwapchainHeight = height;

	//We request the number of images using surface capabilities.
	VkSurfaceCapabilitiesKHR surfaceCaps{};
	if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_PhysicalDevice, m_Surface, &surfaceCaps) != VK_SUCCESS)
	{
		ShowError(m_Window, "Couldn't get surface capabilities");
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
		.imageExtent {.width = m_SwapchainWidth, .height = m_SwapchainHeight },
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
			ShowError(m_Window, std::format("Not able to create image view {0}", i));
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
			ShowError(m_Window, std::format("Not able to create render complete semaphore {0}", index));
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
		.extent {.width = m_SwapchainWidth, .height = m_SwapchainHeight, .depth = 1},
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
		ShowError(m_Window, "Unable to create depth image!!");
		return false;
	}

	//Here, just setting up depth buffer/image is not enough, we need to create image view for this.
	VkImageViewCreateInfo depthImageViewCreateInfo
	{
		.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
		.image = m_DepthImage,
		.viewType = VK_IMAGE_VIEW_TYPE_2D,
		.format = DepthFormat,
		.subresourceRange {.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, .levelCount = 1, .layerCount = 1 }
	};

	if (vkCreateImageView(m_LogicalDevice, &depthImageViewCreateInfo, nullptr, &m_DepthImageView) != VK_SUCCESS)
	{
		ShowError(m_Window, "Unable to create depth image view!!");
		return false;
	}

	return true;
}

bool ParticleSystemTest::CreateShaders()
{
	if (m_VertexShader = CreateShaderModule("particle_system_render_shader.vert", shaderc_vertex_shader); m_VertexShader == VK_NULL_HANDLE)
	{
		ShowError(m_Window, "Vertex shader does not get created!!");
		return false;
	}

	if (m_FragmentShader = CreateShaderModule("particle_system_render_shader.frag", shaderc_fragment_shader); m_FragmentShader == VK_NULL_HANDLE)
	{
		ShowError(m_Window, "Fragment shader does not get created!!");
		return false;
	}


	return true;
}

bool ParticleSystemTest::CreateDescriptorSets()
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

VkShaderModule ParticleSystemTest::CreateShaderModule(const std::string& fileName, shaderc_shader_kind kind) const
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
		ShowError(m_Window, std::format("Specified shader not found at file path {0} !", realPathStr));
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
		ShowError(m_Window, std::format("Creation of shader module {0} failed!!", fileName));
		return VK_NULL_HANDLE;
	}

	std::cout << "Compilation successful." << std::endl;
	return shaderModule;
}

VkPipeline ParticleSystemTest::CreateGraphicsPipeline()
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

bool ParticleSystemTest::CreateSyncResources()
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
	for (ParticleSystemFrameResources& resources : m_FrameResources)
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

bool ParticleSystemTest::CreateCommandBuffers()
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
	for (ParticleSystemFrameResources& resources : m_FrameResources)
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

bool ParticleSystemTest::CreateCommonResources()
{
	
	//Fallback 1x1 white texture base color texture
	uint32_t whitePixelData = 0xFFFFFFFF;
	Image whitePixel
	{
		.Width = 1,
		.Height = 1,
		.Channels = 4,
		.Usage = ImageUsage::SRGB,
		.Data = reinterpret_cast<unsigned char*>(&whitePixelData),
		.GpuImageID = 1,
		.SourcePath = "Particle System Default Texture"
	};

	VkCommandBuffer whiteImageCmdBuffer = StartTransientCommandBuffer();
	auto [whiteImageID, whiteStagingBuffer] = CreateImage(whiteImageCmdBuffer,
		whitePixel);

	m_PSDefaultImageID = whiteImageID;
	SubmitTransientCommandBuffer(whiteImageCmdBuffer);
	vmaDestroyBuffer(m_Allocator, whiteStagingBuffer.Buffer, whiteStagingBuffer.Allocation);

	Material material;
	material.BaseColor = glm::vec4(1, 1, 1, 1);
	material.Roughness = 0.0f;
	material.BaseColorTextureIndex = m_PSDefaultImageID - 1;
	material.MetallicRoughnessTextureIndex = m_PSDefaultImageID - 1;

	m_Materials.push_back(material);
	m_PSDefaultMaterialID = m_Materials.size();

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
			.ImageID = m_PSDefaultImageID,
			.SamplerID = whiteSamplerID
		});

	UpdateTextureDescriptors();

	return true;
}

bool ParticleSystemTest::CreateVertexAndIndexBuffers()
{
	constexpr size_t vertexBufferBytes = 64 * 1024 * 1024; //64 MB vertex budget
	constexpr size_t indexBufferBytes = 32 * 1024 * 1024; //32 MB index budget
	uint32_t i = 0;

	for (ParticleSystemFrameResources& resource : m_FrameResources)
	{
		resource.VertexBuffer = CreateBuffer(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
			vertexBufferBytes, true, VMA_MEMORY_USAGE_AUTO);


		if (!resource.VertexBuffer.Buffer)
		{
			ShowError(m_Window, std::format("Can't create vertex buffer for frame resource at index {0}", i));
			return false;
		}

		resource.IndexBuffer = CreateBuffer(VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
			VK_BUFFER_USAGE_TRANSFER_DST_BIT,
			indexBufferBytes,
			true,
			VMA_MEMORY_USAGE_AUTO);

		if (!resource.IndexBuffer.Buffer)
		{
			ShowError(m_Window, std::format("Can't create index buffer for frame resource at index {0}", i));
			return false;
		}
		i++;
	}

	return true;
}

bool ParticleSystemTest::CreateIndirectDrawBuffers()
{
	for (ParticleSystemFrameResources& resource : m_FrameResources)
	{
		const size_t indirectBuffByteSize = MaxParticles * sizeof(VkDrawIndexedIndirectCommand);

		resource.IndirectDrawBuffer = CreateBuffer(VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,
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

		const size_t renderItemByteSize = MaxParticles * sizeof(RenderItem);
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

bool ParticleSystemTest::CreateResourceBuffers()
{
	uint32_t i = 0;
	for (ParticleSystemFrameResources& resource : m_FrameResources)
	{
		const size_t bufferSize = MaxLights * sizeof(Light);
		resource.LightBuffer = CreateBuffer(VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
			VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
			bufferSize,
			true,
			VMA_MEMORY_USAGE_AUTO);

		if (!resource.LightBuffer.Buffer)
		{
			ShowError(m_Window, std::format("Failed to create light buffer at index {0}", i));
			return false;
		}
		i++;
	}
	return true;
}

bool ParticleSystemTest::CreateMaterialBuffers()
{
	uint32_t i = 0;
	for (ParticleSystemFrameResources& resource : m_FrameResources)
	{
		const size_t bufferSize = m_Materials.size() * sizeof(Material);
		resource.MaterialBuffer = CreateBuffer(VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
			VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
			bufferSize,
			true,
			VMA_MEMORY_USAGE_AUTO);

		if (!resource.MaterialBuffer.Buffer)
		{
			ShowError(m_Window, std::format("Unable to create material buffer at index {0}", i));
			return false;
		}
		i++;
	}
	return true;
}


VkCommandBuffer ParticleSystemTest::StartTransientCommandBuffer()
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

std::pair<uint32_t, GPUBuffer> ParticleSystemTest::CreateImage(VkCommandBuffer commandBuffer, const Image& image)
{
	VkFormat imageFormat = (image.Usage == ImageUsage::SRGB) ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
	VkImageCreateInfo imageInfo
	{
		.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
		.imageType = VK_IMAGE_TYPE_2D,
		.format = imageFormat,
		.extent {.width = static_cast<uint32_t>(image.Width), .height = static_cast<uint32_t>(image.Height), .depth = 1},
		.mipLevels = 1,
		.arrayLayers = 1,
		.samples = VK_SAMPLE_COUNT_1_BIT,
		.tiling = VK_IMAGE_TILING_OPTIMAL,
		.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED
	};

	VmaAllocationCreateInfo allocInfo{ .usage = VMA_MEMORY_USAGE_AUTO };
	GPUImage gpuImage;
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
		.imageSubresource {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1},
		.imageExtent {.width = static_cast<uint32_t>(image.Width), .height = static_cast<uint32_t>(image.Height), .depth = 1}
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

	m_Images.push_back(gpuImage);

	const uint32_t imageID = m_Images.size();
	return { imageID, stageBuffer };
}

void ParticleSystemTest::SubmitTransientCommandBuffer(VkCommandBuffer commandBuffer)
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

GPUBuffer ParticleSystemTest::CreateBuffer(VkBufferUsageFlags usage, size_t byteSize, bool mappable, VmaMemoryUsage memoryUsage)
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

void ParticleSystemTest::MapCopyBufferData(const GPUBuffer& buffer, size_t bufferOffset, void* data, size_t byteSize)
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

void ParticleSystemTest::UpdateTextureDescriptors()
{
	std::vector<VkDescriptorImageInfo> imageDescriptors;
	imageDescriptors.reserve(m_Textures.size());

	for (const Texture& texture : m_Textures)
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