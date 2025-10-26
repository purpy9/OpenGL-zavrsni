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
	Camera(glm::vec3 position = glm::vec3(0.0f, 0.0f, 0.0f));

	glm::mat4 GetViewMatrix() const;
	glm::vec3 GetPosition() const;
	glm::vec3 GetFront() const { return mFront; }
	glm::vec3 GetUp() const { return mUp; }
	glm::vec3 GetRight() const { return mRight; }

	void UpdateInput(GLFWwindow* window, float deltaTime, bool canCaptureInput);
	//void Focus(const glm::vec3& newTarget);

	bool IsInFlyMode() const;
	bool IsDragging() const;
	void ProcessMouseScroll(double yoffset);

private:
	glm::vec3 mPosition, mTarget, mFront, mUp, mRight, mWorldUp;
	float mYaw, mPitch;
	float mMovementSpeed, mFlyMouseSensitivity, mOrbitMouseSensitivity, mZoomSensitivity;
	float mDistance;
	CameraMode mCurrentMode;
	bool mIsRmbPressed = false;
	double mLastX = 0.0;
	double mLastY = 0.0;
	bool mFirstMouse = true;
	bool mIsDragging = false;

	void processMouseMovement(double xpos, double ypos);
};

#endif