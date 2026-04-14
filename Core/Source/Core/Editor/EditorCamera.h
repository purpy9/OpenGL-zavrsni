#ifndef EDITORCAMERA_H
#define EDITORCAMERA_H

#include <glm.hpp>
#define GLFW_INCLUDE_NONE
#include <glfw3.h>

enum class EditorCameraMode {
	Orbit,
	Fly
};

class EditorCamera
{
public:
	EditorCamera(glm::vec3 position = glm::vec3(0.0f, 0.0f, 0.0f));

	glm::mat4 GetViewMatrix() const;
	glm::vec3 GetPosition() const;
	glm::vec3 GetFront() const { return mFront; }
	glm::vec3 GetUp() const { return mUp; }
	glm::vec3 GetRight() const { return mRight; }

	void UpdateInput(GLFWwindow* window, float deltaTime, bool viewportHovered, bool forceAbort);

	bool IsInFlyMode() const;
	bool IsDragging() const;
	void ProcessMouseScroll(double yoffset, bool altPressed);

private:
	// Camera vectors
	glm::vec3 mPosition;
	glm::vec3 mFront;
	glm::vec3 mUp;
	glm::vec3 mRight;
	glm::vec3 mWorldUp;

	// Orbit mode
	glm::vec3 mPivot;
	float mDistance;

	// Fly mode
	float mYaw;
	float mPitch;

	// Settings
	float mOrbitSensitivity;
	float mPanSensitivity;
	float mZoomSensitivity;
	float mFlyMovementSpeed;
	float mFlyMouseSensitivity;

	// Input state
	EditorCameraMode mCurrentMode;
	bool mIsAltPressed;
	bool mIsRmbPressed;
	bool mIsDragging;
	bool mFirstMouse;
	double mLastX;
	double mLastY;

	void updateCameraVectors();
	void processOrbitRotation(double xOffset, double yOffset);
	void processPan(double xOffset, double yOffset);
	void processFlyMovement(GLFWwindow* window, float deltaTime);
	void processFlyRotation(double xPos, double yPos);
	void calculatePositionFromPivot();
};

#endif //!EDITORCAMERA_H