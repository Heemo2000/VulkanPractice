#include "Particle.h"

Particle::Particle(const InitialParticleData& data) : m_Data(data), 
													  m_Transform(glm::vec3(0.0f, 0.0f, 0.0f), glm::quat(1.0f, 0.0f, 0.0f, 0.0f), glm::vec3(1.0f, 1.0f, 1.0f))
{
	
}

void Particle::Update(const float& deltaTime)
{
	glm::vec3 nextPosition = m_Transform.GetPosition() + m_Data.MoveDirection * m_Data.Speed * deltaTime;
	
	m_Transform.SetPosition(nextPosition);

	m_ElapsedTime += deltaTime;
}

float Particle::GetElapsedTime()
{
	return m_ElapsedTime;
}

glm::mat4 Particle::GetTransformMat()
{
	return m_Transform.GetTransformMat();
}

const bool Particle::IsTimeOut()
{
	return m_ElapsedTime > m_Data.Duration;
}
