#pragma once
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "Transform.h"
class Camera
{
public:
	Camera() = delete;
	Camera(Camera&& camera) = delete;
	Camera(Camera& camera) = delete;
	Camera(glm::vec3 initialTranslation, float fovY, float nearPlane, float farPlane);

public:
	void SetPitch(const float& pitch);
	void SetYaw(const float& yaw);
	void SetAspectRatio(const float& aspectRatio);
	void SetTranslation(const glm::vec3& translation);

	glm::mat4 GetProjectionMatrix();
	glm::mat4 GetViewMatrix();
	float GetPitch();
	float GetYaw();
	glm::vec3 GetRight();
	glm::vec3 GetForward();
	glm::vec3 GetUp();
	glm::vec3 GetTranslation();

private:
	float m_FovY = 60.0f;
	float m_NearPlane = 0.01f;
	float m_FarPlane = 1000.0f;
	
	Transform m_Transform;

	glm::mat4 m_ProjectionMat = glm::mat4(1.0);
	glm::mat4 m_ViewMat = glm::mat4(1.0);
	float m_AspectRatio = 1.0f;

	bool m_DirtyProjection = false;
	bool m_DirtyView = false;
};