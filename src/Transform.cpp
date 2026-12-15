#include "Transform.h"


Transform::Transform(glm::vec3 position, glm::quat rotation, glm::vec3 scale) : m_Position(position),
																				m_Rotation(rotation),
																				m_Scale(scale),
																				m_TransformMat(glm::mat4(1.0f)),
																				m_Dirty(true)
{

}

void Transform::SetPitch(const float& pitch)
{
	m_Pitch = pitch;
	m_Dirty = true;
}

void Transform::SetYaw(const float& yaw)
{
	m_Yaw = yaw;
	m_Dirty = true;
}

void Transform::SetRoll(const float& roll)
{
	m_Roll = roll;
	m_Dirty = true;
}

void Transform::SetPosition(const glm::vec3& position)
{
	m_Position = position;
	m_Dirty = true;
}

void Transform::SetScale(const glm::vec3& scale)
{
	m_Scale = scale;
	m_Dirty = true;
}

void Transform::SetTransformMat(const glm::mat4& transformMat)
{
	m_TransformMat = transformMat;
	m_Dirty = false;
}

float Transform::GetPitch()
{
	return m_Pitch;
}

float Transform::GetYaw()
{
	return m_Yaw;
}

float Transform::GetRoll()
{
	return m_Roll;
}

glm::vec3 Transform::GetRight()
{
	return m_Right;
}

glm::vec3 Transform::GetForward()
{
	return m_Forward;
}

glm::vec3 Transform::GetUp()
{
	return m_Up;
}

glm::vec3 Transform::GetPosition()
{
	return m_Position;
}

glm::quat Transform::GetRotation()
{
	return m_Rotation;
}

glm::vec3 Transform::GetScale()
{
	return m_Scale;
}

glm::mat4 Transform::GetPositionMat()
{
	return glm::translate(glm::mat4(1.0f), -m_Position);
}

glm::mat4 Transform::GetRotationMat()
{
	return glm::mat4_cast(glm::conjugate(glm::quat(glm::vec3(m_Pitch, m_Yaw, m_Roll))));
}

glm::mat4 Transform::GetScaleMat()
{
	return glm::scale(glm::mat4(1.0f), m_Scale);
}

glm::mat4 Transform::GetTransformMat()
{
	if (m_Dirty)
	{
		glm::quat rotation = glm::quat(glm::vec3(m_Pitch, m_Yaw, m_Roll));

		glm::mat3 rotationMat = glm::mat3_cast(rotation);

		m_Right = rotationMat[0];
		m_Up = rotationMat[1];
		m_Forward = -rotationMat[2];

		m_TransformMat = GetScaleMat() * GetRotationMat(rotation) * GetPositionMat();

		m_Dirty = false;
	}
	return m_TransformMat;
}

glm::mat4 Transform::GetRotationMat(glm::quat& rotation)
{
	return glm::mat4_cast(glm::conjugate(rotation));
}
