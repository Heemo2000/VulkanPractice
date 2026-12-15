#include "Camera.h"
#include <glm/gtc/quaternion.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include<glm/gtx/matrix_decompose.hpp>

Camera::Camera(glm::vec3 initialTranslation, float fovY, float nearPlane, float farPlane) :
	m_Transform(initialTranslation, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), glm::vec3(1.0f, 1.0f, 1.0f)),
	m_FovY(fovY),
	m_NearPlane(nearPlane),
	m_FarPlane(farPlane),
	m_DirtyProjection(true),
	m_DirtyView(true)
{

}

void Camera::SetPitch(const float& pitch)
{
	m_Transform.SetPitch(pitch);
	m_DirtyView = true;
}

void Camera::SetYaw(const float& yaw)
{
	m_Transform.SetYaw(yaw);
	m_DirtyView = true;
}

void Camera::SetAspectRatio(const float& aspectRatio)
{
	m_AspectRatio = aspectRatio;
	m_DirtyProjection = true;
}

void Camera::SetTranslation(const glm::vec3& translation)
{
	m_Transform.SetPosition(translation);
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
		m_ViewMat = m_Transform.GetTransformMat() / m_Transform.GetScaleMat();
		m_DirtyView = false;
	}
	return m_ViewMat;
}

float Camera::GetPitch()
{
	return m_Transform.GetPitch();
}

float Camera::GetYaw()
{
	return m_Transform.GetYaw();
}

glm::vec3 Camera::GetRight()
{
	return m_Transform.GetRight();
}

glm::vec3 Camera::GetForward()
{
	return m_Transform.GetForward();
}

glm::vec3 Camera::GetUp()
{
	return m_Transform.GetUp();
}

glm::vec3 Camera::GetTranslation()
{	
	return m_Transform.GetPosition();
}

