#pragma once
#include "../Resources.h"
#include <glm/gtc/matrix_transform.hpp>

struct ParticleMeshData
{
    std::vector<Vertex> Vertices;
    std::vector<uint32_t> Indices;
    Material ParticleSystemMaterial;

    static ParticleMeshData Sphere()
    {
        ParticleMeshData sphereMesh;

        constexpr float pi = glm::pi<float>();
        constexpr int stacks = 8;
        constexpr int sectors = 8;
        constexpr float radius = 10.0f;

        for (uint32_t i = 0; i <= stacks; ++i)
        {
            float v = float(i) / stacks;            // 0 at top pole, 1 at bottom pole
            float phi = pi * 0.5f - v * pi;         // +90° to -90°
            float y = std::sin(phi);
            float ringRadius = std::cos(phi);

            for (uint32_t j = 0; j <= sectors; ++j) // sectors + 1: duplicate seam vertex for UVs
            {
                float u = float(j) / sectors;
                float theta = u * 2.0f * pi;

                glm::vec3 n(ringRadius * std::cos(theta), y, ringRadius * std::sin(theta));

                Vertex vert;
                vert.Normal = n;                    // unit sphere: normal == normalized position
                vert.Position = n * radius;
                vert.UV = glm::vec2(u, v);          // V = 0 at top (Vulkan / glTF convention)
                vert.Color = glm::vec3(1.0f);
                sphereMesh.Vertices.push_back(vert);
            }
        }

        for (uint32_t i = 0; i < stacks; ++i)
        {
            for (uint32_t j = 0; j < sectors; ++j)
            {
                uint32_t k1 = i * (sectors + 1) + j;
                uint32_t k2 = k1 + sectors + 1;

                if (i != 0)                         // skip degenerate triangle at top pole
                {
                    sphereMesh.Indices.push_back(k1);
                    sphereMesh.Indices.push_back(k1 + 1);
                    sphereMesh.Indices.push_back(k2 + 1);
                }
                if (i != stacks - 1)                // skip degenerate triangle at bottom pole
                {
                    sphereMesh.Indices.push_back(k1);
                    sphereMesh.Indices.push_back(k2 + 1);
                    sphereMesh.Indices.push_back(k2);
                }
            }
        }

        return sphereMesh;
    }
};

struct ParticleSystemData
{
    bool Looping = true;
    float TotalDuration = 1.0f;
    uint32_t MaxParticles = 50;
    float MinParticleSpeed = 1.0f;
    float MaxParticleSpeed = 3.0f;
    float MinParticleDuration = 0.5f;
    float MaxParticleDuration = 1.0f;
    float MinParticleSize = 0.5f;
    float MaxParticleSize = 2.0f;
    uint32_t ParticlesGenerateCount = 5;
    ParticleMeshData Mesh = ParticleMeshData::Sphere();
};
