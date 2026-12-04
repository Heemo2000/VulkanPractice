#include "Camera.h"
#include <glm/gtc/quaternion.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include<glm/gtx/matrix_decompose.hpp>

Camera::Camera(glm::vec3 initialTranslation, float fovY, float nearPlane, float farPlane) :
	m_Translation(initialTranslation),
	m_FovY(fovY),
	m_NearPlane(nearPlane),
	m_FarPlane(farPlane)
{

}

void Camera::SetPitch(const float& pitch)
{
	m_Pitch = pitch;
	m_DirtyView = true;
}

void Camera::SetYaw(const float& yaw)
{
	m_Yaw = yaw;
	m_DirtyView = true;
}

void Camera::SetAspectRatio(const float& aspectRatio)
{
	m_AspectRatio = aspectRatio;
	m_DirtyProjection = true;
}

void Camera::SetTranslation(const glm::vec3& translation)
{
	m_Translation = translation;
	m_DirtyView = true;
}

glm::mat4 Camera::GetProjectionMatrix()
{
	if (m_DirtyProjection)
	{
		m_ProjectionMat = glm::perspectiveRH(glm::radians(m_FovY), m_AspectRatio, m_NearPlane, m_FarPlane);
		m_DirtyProjection = false;
	}
	return m_ProjectionMat;
}

glm::mat4 Camera::GetViewMatrix()
{
	if (m_DirtyView)
	{
		glm::quat rotation = glm::quat(glm::vec3(m_Pitch, m_Yaw, 0.0f));

		glm::mat3 rotationMat = glm::mat3_cast(rotation);

		m_Right = rotationMat[0];
		m_Up = rotationMat[1];
		m_Forward = -rotationMat[2];

		m_ViewMat = glm::mat4_cast(glm::conjugate(rotation)) * glm::translate(glm::mat4(1.0f), -m_Translation);
		m_DirtyView = false;
	}
	return m_ViewMat;
}

float Camera::GetPitch()
{
	return m_Pitch;
}

float Camera::GetYaw()
{
	return m_Yaw;
}

glm::vec3 Camera::GetRight()
{
	return m_Right;
}

glm::vec3 Camera::GetForward()
{
	return m_Forward;
}

glm::vec3 Camera::GetUp()
{
	return m_Up;
}

glm::vec3 Camera::GetTranslation()
{	
	return m_Translation;
}

