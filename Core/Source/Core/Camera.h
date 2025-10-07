#ifndef CAMERA_H
#define CAMERA_H

#include <glm.hpp>
#include <glfw3.h>

enum class CameraMode {
	Orbit,
	Fly
};

class Camera
{
public:
	glm::vec3 Position, Target, Front, Up, Right, WorldUp;
	
	float Yaw, Pitch;
	float MovementSpeed, FlyMouseSensitivity, OrbitMouseSensitivity, ZoomSensitivity;
	float Distance;

	Camera(glm::vec3 position = glm::vec3(0.0f, 0.0f, 0.0f));

	glm::mat4 GetViewMatrix();
	glm::vec3 GetPosition() const;

	void Update(GLFWwindow* window, float deltaTime);
	void Focus(const glm::vec3& newTarget);

	bool IsInFlyMode() const;
	bool IsDragging() const;

	void ProcessMouseScroll(double yOffset);


private:
	CameraMode mCurrentMode;

	bool mIsRmbPressed = false;
	double mLastX, mLastY = 0.0;
	bool mFirstMouse = true;
	bool mIsDragging = false;

	void processMouseMovement(double xpos, double ypos);
	void updateCameraVectors();
};

#endif