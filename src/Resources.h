#pragma once
#include<glm/glm.hpp>
#include <string>

struct Vertex
{
	glm::vec3 Position = glm::vec3(0.0);
	glm::vec3 Color = glm::vec3(1.0);
	glm::vec3 Normal = glm::vec3(0.0);
	glm::vec2 UV = glm::vec2(0.0);
};


enum class ImageUsage
{
	Unknown = -1,
	SRGB,
	NonColor
};

struct Image
{
	int Width;
	int Height;
	int Channels;
	ImageUsage Usage = ImageUsage::Unknown;
	unsigned char* Data;
	uint32_t GpuImageID = 0;
	std::string SourcePath;
};

struct SubMesh
{
	size_t VertexStart = 0;
	size_t VertexCount = 0;
	size_t IndexStart = 0;
	size_t IndexCount = 0;
	uint32_t MaterialID = 0;
};

struct Mesh
{
	std::string Name;
	std::vector<SubMesh> SubMeshes;
};

struct Texture
{
	std::string Name;
	uint32_t ImageID = 0;
	uint32_t SamplerID = 0;
};

struct Material
{
	glm::vec4 BaseColor = glm::vec4(1, 1, 1, 1);
	float Roughness = 0.0f;
	uint32_t BaseColorTextureIndex = 0;
	uint32_t MetallicRoughnessTextureIndex = 0;
};

