#pragma once
#include<glm/glm.hpp>
#include <string>

struct Vertex
{
	glm::vec3 Position;
	glm::vec3 Color;
	glm::vec3 Normal;
	glm::vec2 UV;
};

struct Image
{
	int Width;
	int Height;
	int Channels;
	unsigned char* Data;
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

