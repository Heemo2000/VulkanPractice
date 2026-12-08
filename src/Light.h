#pragma once
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

enum class LightType
{
	Directional = 0,
	Point,
	Spot
};

struct Light
{
	LightType Type = LightType::Directional;
	glm::vec3 Position = glm::vec3(0.0f);
	glm::vec3 Color = glm::vec3(1.0f);
	glm::vec3 Direction = glm::vec3(0.0f, 0.0f, -1.0f);
	float Intensity = 1.0f;
	float IntensityFactor = 1.0f;
	float Range = 30.0f;
	float InnerConeAngle = 0.0f;
	float OuterConeAngle = glm::quarter_pi<float>();
};