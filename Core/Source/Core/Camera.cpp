#define GLM_ENABLE_EXPERIMENTAL
#include "Camera.h"
#include <glm.hpp>
#include <gtc/matrix_transform.hpp>
#include <gtc/quaternion.hpp>
#include <gtx/quaternion.hpp>
#include <imgui.h>
#include <iostream>

Camera::Camera(glm::vec3 position)
	: Position(position), Target(0.0f, 0.0f, 0.0f), WorldUp(0.0f, 0.0f, 1.0f),
	MovementSpeed(5.0f), FlyMouseSensitivity(0.1f), OrbitMouseSensitivity(0.2f),
	ZoomSensitivity(1.0f), mCurrentMode(CameraMode::Orbit) {

	Distance = glm::length(Position - Target);

	float initialYaw = 45.0f;
	float initialPitch = -30.0f;

	glm::vec3 front;
	front.x = cos(glm::radians(initialPitch)) * cos(glm::radians(initialYaw));
	front.y = cos(glm::radians(initialPitch)) * sin(glm::radians(initialYaw));
	front.z = sin(glm::radians(initialPitch));
	Front = glm::normalize(front);

	Right = glm::normalize(glm::cross(Front, WorldUp));
	Up = glm::normalize(glm::cross(Right, Front));
}

glm::mat4 Camera::GetViewMatrix() {
	if (mCurrentMode == CameraMode::Orbit) {
		Position = Target - Front * Distance;
		return glm::lookAt(Position, Target, Up);
	}
	else {
		return glm::lookAt(Position, Position + Front, Up);
	}
}

glm::vec3 Camera::GetPosition() const {
	return mCurrentMode == CameraMode::Orbit ? Target - Front * Distance : Position;
}

void Camera::Update(GLFWwindow* window, float deltaTime) {
	bool rmbPressed = ImGui::IsKeyDown(ImGuiKey_MouseRight);

	if (rmbPressed && !mIsRmbPressed) {
		mCurrentMode = CameraMode::Fly;
		glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
		mFirstMouse = true;
	}
	else if (!rmbPressed && mIsRmbPressed) {
		mCurrentMode = CameraMode::Orbit;
		glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);

		Target = Position + Front * Distance;
	}
	mIsRmbPressed = rmbPressed;

	double xPos, yPos;
	glfwGetCursorPos(window, &xPos, &yPos);

	if (mCurrentMode == CameraMode::Fly) {
		processMouseMovement(xPos, yPos);

		float vel = MovementSpeed * deltaTime;

		if (ImGui::IsKeyDown(ImGuiKey_LeftShift)) vel *= 3.0f;
		if (ImGui::IsKeyDown(ImGuiKey_LeftCtrl)) vel *= 0.2f;

		if (ImGui::IsKeyDown(ImGuiKey_W)) Position += Front * vel;
		if (ImGui::IsKeyDown(ImGuiKey_S)) Position -= Front * vel;
		if (ImGui::IsKeyDown(ImGuiKey_D)) Position += Right * vel;
		if (ImGui::IsKeyDown(ImGuiKey_A)) Position -= Right * vel;
		if (ImGui::IsKeyDown(ImGuiKey_E)) Position += WorldUp * vel;
		if (ImGui::IsKeyDown(ImGuiKey_Q)) Position -= WorldUp * vel;
	}
	else { // Orbit Mode
		bool altPressed = ImGui::IsKeyDown(ImGuiKey_LeftAlt);
		bool lmbPressed = ImGui::IsKeyDown(ImGuiKey_MouseLeft);
		bool mmbPressed = ImGui::IsKeyDown(ImGuiKey_MouseMiddle);

		if (altPressed && !mIsDragging && (lmbPressed || mmbPressed)) {
			mIsDragging = true;
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
			mFirstMouse = true;
		}

		if (mIsDragging) {
			if (lmbPressed) { // Orbit
				processMouseMovement(xPos, yPos);
			}
			else if (mmbPressed) { // Pan
				if (!mFirstMouse) {
					float xOffset = (float)(xPos - mLastX) * 0.02f;
					float yOffset = (float)(yPos - mLastY) * 0.02f;
					Target -= Right * xOffset;
					Target += Up * yOffset;
				}
				mLastX = xPos;
				mLastY = yPos;
				mFirstMouse = false;
			}
		}

		if (mIsDragging && (!altPressed || (!lmbPressed && !mmbPressed))) {
			mIsDragging = false;
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
		}

		if (!mIsDragging) mFirstMouse = true;
	}
}

void Camera::Focus(const glm::vec3& newTarget) {
	Target = newTarget;
	mCurrentMode = CameraMode::Orbit;

	Position = Target - Front * Distance;

	Front = glm::normalize(Target - Position);
	Right = glm::normalize(glm::cross(Front, WorldUp));
	Up = glm::normalize(glm::cross(Right, Front));
}

bool Camera::IsInFlyMode() const {
	return mCurrentMode == CameraMode::Fly;
}

bool Camera::IsDragging() const {
	return mIsDragging;
}

void Camera::ProcessMouseScroll(double yoffset) {
	if (mCurrentMode == CameraMode::Fly) {
		MovementSpeed += (float)yoffset * ZoomSensitivity;
		MovementSpeed = glm::max(MovementSpeed, 0.1f);
	}
	else {
		Distance -= (float)yoffset * ZoomSensitivity;
		Distance = glm::clamp(Distance, 1.0f, 100.0f);
	}
}

void Camera::processMouseMovement(double xpos, double ypos) {
	if (mFirstMouse) {
		mLastX = xpos;
		mLastY = ypos;
		mFirstMouse = false;
	}

	double xOffset = xpos - mLastX;
	double yOffset = mLastY - ypos;

	mLastX = xpos;
	mLastY = ypos;

	float sens = (mCurrentMode == CameraMode::Fly) ? FlyMouseSensitivity : OrbitMouseSensitivity;
	xOffset *= sens;
	yOffset *= sens;

	if (mCurrentMode == CameraMode::Fly) {
		glm::quat yawRotation = glm::angleAxis(glm::radians((float)-xOffset), WorldUp);
		glm::quat pitchRotation = glm::angleAxis(glm::radians((float)yOffset), Right);

		glm::quat orientationChange = yawRotation * pitchRotation;

		Front = glm::rotate(orientationChange, Front);
		Right = glm::normalize(glm::cross(Front, WorldUp));
		Up = glm::normalize(glm::cross(Right, Front));
	}
	else { // Orbit Mode
		glm::vec3 offset = Position - Target;
		float distance = glm::length(offset);

		float currentPitch = glm::degrees(asin(offset.z / distance));
		float currentYaw = glm::degrees(atan2(offset.y, offset.x));

		currentYaw += xOffset;
		currentPitch += yOffset;

		currentPitch = glm::clamp(currentPitch, -89.0f, 89.0f);

		offset.x = distance * cos(glm::radians(currentPitch)) * cos(glm::radians(currentYaw));
		offset.y = distance * cos(glm::radians(currentPitch)) * sin(glm::radians(currentYaw));
		offset.z = distance * sin(glm::radians(currentPitch));

		Position = Target + offset;
		Front = glm::normalize(Target - Position);

		Right = glm::normalize(glm::cross(Front, WorldUp));
		Up = glm::normalize(glm::cross(Right, Front));
	}
}