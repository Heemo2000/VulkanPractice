#pragma once
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
class Transform
{
public:
	
	Transform(glm::vec3 position, glm::quat rotation, glm::vec3 scale);

public:
	void SetPitch(const float& pitch);
	void SetYaw(const float& yaw);
	void SetRoll(const float& roll);

	void SetPosition(const glm::vec3& position);
	
	void SetScale(const glm::vec3& scale);

	void SetTransformMat(const glm::mat4& transformMat);

	float GetPitch();
	float GetYaw();
	float GetRoll();

	glm::vec3 GetRight();
	glm::vec3 GetForward();
	glm::vec3 GetUp();

	glm::vec3 GetPosition();
	glm::quat GetRotation();
	glm::vec3 GetScale();

	glm::mat4 GetPositionMat();
	glm::mat4 GetRotationMat();
	glm::mat4 GetScaleMat();
	glm::mat4 GetTransformMat();

private:
	glm::mat4 GetRotationMat(glm::quat& rotation);
private:

	glm::vec3 m_Position = glm::vec3(0.0f);
	glm::quat m_Rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
	glm::vec3 m_Scale = glm::vec3(1.0f);

	glm::vec3 m_Right = glm::vec3(1, 0, 0);
	glm::vec3 m_Up = glm::vec3(0, 1, 0);
	glm::vec3 m_Forward = glm::vec3(0, 0, -1);
	float m_Pitch = 0.0f;
	float m_Yaw = 0.0f;
	float m_Roll = 0.0f;

	glm::mat4 m_TransformMat;

	bool m_Dirty = false;
};