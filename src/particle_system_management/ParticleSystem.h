#pragma once
#include<utility>
#include<vector>
#include <random>
#include <glm/glm.hpp>
#include "ParticleResources.h"
#include "Particle.h"
#include "../Transform.h"
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/compatibility.hpp>


class ParticleSystem
{
public:
    ParticleSystem();
    ParticleSystem(glm::vec3 position, glm::quat rotation, glm::vec3 scale, ParticleSystemData& data);

public:
    void Start();
    void Update(const float& deltaTime);
    void Stop();

public:
    const std::vector<Particle>& GetParticles();
    const ParticleSystemData& GetData();

private:
    void InstantiateNewParticle();
    void UpdateParticles(const float& deltaTime);
    void RemoveTimeoutParticles();
private:
    ParticleSystemData m_Data;
    bool m_OnGoing = false;
    float m_OnGoingOverallDuration = 0.0f;
    float m_OnGoingParticleDuration = 0.0f;
    float m_CurrentParticleDuration = 0.0f;
    bool m_ResetTimer = false;

    std::vector<Particle> m_Particles;
    
    std::mt19937 m_RandomGenerator;
    std::uniform_real_distribution<float> m_URD_Duration;
    std::uniform_real_distribution<float> m_URD_Size;
    std::uniform_real_distribution<float> m_URD_Regular;
    std::uniform_real_distribution<float> m_URD_RegularZeroOne;
    Transform m_Transform;
};