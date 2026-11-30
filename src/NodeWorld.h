#pragma once
#include<vector>
#include<glm/glm.hpp>
#include<glm/gtc/quaternion.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include<glm/gtx/matrix_decompose.hpp>

class Node
{
private:
	glm::vec3 m_Translation = glm::vec3(0, 0, 0);
	glm::vec3 m_Scale = glm::vec3(1, 1, 1);
	glm::quat m_Rotation = glm::quat(1, 0, 0, 0);
	glm::mat4 m_Transform = glm::mat4(1);
	bool m_Dirty = false;

public:
	uint32_t MeshID = 0;
	uint32_t ParentID = 0;
	uint32_t NextSiblingID = 0;
	uint32_t FirstChildID = 0;

public:
	glm::vec3 GetTranslation()
	{
		return m_Translation;
	}

	void SetTranslation(const glm::vec3 &translation)
	{
		m_Translation = translation;
		m_Dirty = true;
	}

	glm::quat GetRotation()
	{
		return m_Rotation;
	}

	void SetRotation(const glm::quat& rotation)
	{
		m_Rotation = rotation;
		m_Dirty = true;
	}

	glm::vec3 GetScale()
	{
		return m_Scale;
	}

	void SetScale(const glm::vec3& scale)
	{
		m_Scale = scale;
		m_Dirty = true;
	}

	glm::mat4 GetTransform()
	{
		if (m_Dirty)
		{
			glm::mat4 matTranslate = glm::translate(glm::mat4(1), m_Translation);
			glm::mat4 matRotate = glm::mat4_cast(m_Rotation);
			glm::mat4 matScale = glm::translate(glm::mat4(1), m_Scale);

			m_Transform = matTranslate * matRotate * matScale;
			m_Dirty = false;
		}

		return m_Transform;
	}

	void SetTransform(glm::mat4& transform)
	{
		glm::vec3 skew;
		glm::vec4 perspective;
		glm::decompose(transform, m_Scale, m_Rotation, m_Translation, skew, perspective);
		m_Transform = transform;
		m_Dirty = false;
	}
};

class NodeWorld
{
private:
	std::vector<Node> m_Nodes;
	size_t m_MaxNodes = 0;

public:
	void Initialize(size_t maxNodes)
	{
		m_MaxNodes = maxNodes;
		m_Nodes.reserve(maxNodes);
	}

	size_t GetMaxNodes()
	{
		return m_MaxNodes;
	}

	std::pair<Node&, uint32_t> CreateNode()
	{
		assert(m_Nodes.size() < m_MaxNodes && "Node world cannot contain more nodes");
		m_Nodes.push_back(Node{});
		uint32_t nodeID = m_Nodes.size();

		return { m_Nodes[nodeID - 1], nodeID };
	}

	Node& GetNode(uint32_t nodeID)
	{
		assert(nodeID > 0 && "Tried retrieving a node with nil ID");
		return m_Nodes[nodeID - 1];
	}
};