#include "ParticleSystem.h"

ParticleSystem::ParticleSystem() : ParticleSystem(glm::vec3(0.0f), glm::quat(1.0f, 0.0f, 0.0f, 0.0f), glm::vec3(1.0f, 1.0f, 1.0f), m_Data)
{
}

ParticleSystem::ParticleSystem(glm::vec3 position, glm::quat rotation, glm::vec3 scale, ParticleSystemData& data) : m_Data(data), m_Transform(position, rotation, scale)
{

}

void ParticleSystem::Start()
{
	m_OnGoing = true;
	m_OnGoingOverallDuration = 0.0f;
	m_OnGoingParticleDuration = 0.0f;
	std::random_device rd;
	m_RandomGenerator = std::mt19937(rd());
	m_ResetTimer = true;
}

void ParticleSystem::Update(const float& deltaTime)
{
	if (!m_OnGoing)
	{
		return;
	}

	if (m_Data.Looping || m_OnGoingOverallDuration <= m_Data.TotalDuration)
	{
		if (m_ResetTimer)
		{
			m_URD_Duration = std::uniform_real_distribution<float>(m_Data.MinParticleDuration, m_Data.MaxParticleDuration);
			m_URD_Size = std::uniform_real_distribution<float>(m_Data.MinParticleSize, m_Data.MaxParticleSize);
			m_URD_Regular = std::uniform_real_distribution<float>(-1.0f, 1.0f);
			m_URD_RegularZeroOne = std::uniform_real_distribution<float>(0.0f, 1.0f);

			m_CurrentParticleDuration = m_URD_Duration(m_RandomGenerator);
			m_ResetTimer = false;
		}
		else
		{
			m_OnGoingParticleDuration += deltaTime;
			if (m_OnGoingParticleDuration > m_CurrentParticleDuration)
			{
				InstantiateNewParticle();
				m_OnGoingParticleDuration = 0.0f;
				m_ResetTimer = true;
			}
		}

		m_OnGoingOverallDuration += deltaTime;
		UpdateParticles(deltaTime);
		RemoveTimeoutParticles();
	}
}

void ParticleSystem::Stop()
{
	m_OnGoing = false;
	m_OnGoingOverallDuration = m_Data.TotalDuration;
}

const std::vector<Particle>& ParticleSystem::GetParticles()
{
	return m_Particles;
}

const ParticleSystemData& ParticleSystem::GetData()
{
	return m_Data;
}

void ParticleSystem::InstantiateNewParticle()
{
	for (int i = 0; i < m_Data.ParticlesGenerateCount; i++)
	{
		InitialParticleData data;
		data.MoveDirection = glm::vec3(m_URD_RegularZeroOne(m_RandomGenerator), m_URD_RegularZeroOne(m_RandomGenerator), m_URD_RegularZeroOne(m_RandomGenerator));
		data.PSTransformMat = m_Transform.GetTransformMat();
		data.Speed = glm::lerp(m_Data.MinParticleSpeed, m_Data.MaxParticleSpeed, m_URD_RegularZeroOne(m_RandomGenerator));
		data.Duration = m_URD_Duration(m_RandomGenerator);
		Particle particle(data);
		m_Particles.push_back(particle);
	}
}

void ParticleSystem::UpdateParticles(const float& deltaTime)
{
	for (auto& particle : m_Particles)
	{
		particle.Update(deltaTime);
	}
}

void ParticleSystem::RemoveTimeoutParticles()
{
	std::erase_if(m_Particles, [](Particle& p) {return p.IsTimeOut(); });
}
