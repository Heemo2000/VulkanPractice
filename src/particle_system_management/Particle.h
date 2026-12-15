#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "../Transform.h"

struct InitialParticleData
{
	glm::mat4 PSTransformMat = glm::mat4(1.0f);
	glm::vec3 MoveDirection = glm::vec3(1.0f);
	float Speed = 1.0f;
	float Duration = 1.0f;
};

class Particle
{
public:

	Particle(const InitialParticleData& data);
public:
	void Update(const float& deltaTime);

public:
	float GetElapsedTime();
	glm::mat4 GetTransformMat();
	const bool IsTimeOut();

private:
	Transform m_Transform;
	InitialParticleData m_Data;
	float m_ElapsedTime = 0.0f;
};