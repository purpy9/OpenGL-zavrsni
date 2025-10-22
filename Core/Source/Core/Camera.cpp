#define GLM_ENABLE_EXPERIMENTAL
#include "Camera.h"
#include <glm.hpp>
#include <gtc/matrix_transform.hpp>
#include <gtc/quaternion.hpp>
#include <gtx/quaternion.hpp>
#include <imgui.h>
#include <iostream>

Camera::Camera(glm::vec3 position)
	: mPosition(position), mTarget(0.0f, 0.0f, 0.0f), mWorldUp(0.0f, 0.0f, 1.0f),
	mYaw(45.0f), mPitch(-30.0f), mMovementSpeed(5.0f), mFlyMouseSensitivity(0.1f),
	mOrbitMouseSensitivity(0.2f), mZoomSensitivity(1.0f), mCurrentMode(CameraMode::Orbit),
	mIsDragging(false), mIsRmbPressed(false), mFirstMouse(true) {

	mDistance = glm::length(mPosition - mTarget);

	glm::vec3 front;
	front.x = cos(glm::radians(mPitch)) * cos(glm::radians(mYaw));
	front.y = cos(glm::radians(mPitch)) * sin(glm::radians(mYaw));
	front.z = sin(glm::radians(mPitch));
	mFront = glm::normalize(front);

	mRight = glm::normalize(glm::cross(mFront, mWorldUp));
	mUp = glm::normalize(glm::cross(mRight, mFront));
}

glm::mat4 Camera::GetViewMatrix() const {
	if (mCurrentMode == CameraMode::Orbit) {
		glm::vec3 orbitPosition = mTarget - mFront * mDistance;
		return glm::lookAt(orbitPosition, mTarget, mUp);
	}
	else { // Fly Mode
		return glm::lookAt(mPosition, mPosition + mFront, mUp);
	}
}

glm::vec3 Camera::GetPosition() const {
	return mCurrentMode == CameraMode::Orbit ? mTarget - mFront * mDistance : mPosition;
}

void Camera::UpdateInput(GLFWwindow* window, float deltaTime, bool canCaptureInput) {
	if (!canCaptureInput) {
		// Reset states when input is blocked
		if (mIsDragging || mCurrentMode == CameraMode::Fly) {
			mCurrentMode = CameraMode::Orbit;
			mIsDragging = false;
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
			mTarget = mPosition + mFront * mDistance;
		}
		mIsRmbPressed = false;
		return;
	}

	bool rmbPressed = (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS);

	// Handle fly mode activation/deactivation
	if (rmbPressed && !mIsRmbPressed) {
		mPosition = GetPosition();
		mPitch = glm::degrees(asin(mFront.z));
		mYaw = glm::degrees(atan2(mFront.y, mFront.x));
		mCurrentMode = CameraMode::Fly;
		glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
		mFirstMouse = true;
	}
	else if (!rmbPressed && mIsRmbPressed && mCurrentMode == CameraMode::Fly) {
		mCurrentMode = CameraMode::Orbit;
		glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
		mTarget = mPosition + mFront * mDistance;
	}
	mIsRmbPressed = rmbPressed;

	double xPos, yPos;
	glfwGetCursorPos(window, &xPos, &yPos);

	if (mCurrentMode == CameraMode::Fly) {
		// Handle mouse look
		processMouseMovement(xPos, yPos);

		// Handle keyboard movement
		float vel = mMovementSpeed * deltaTime;
		if (ImGui::IsKeyDown(ImGuiKey_LeftShift)) vel *= 3.0f;
		if (ImGui::IsKeyDown(ImGuiKey_LeftCtrl)) vel *= 0.2f;

		if (ImGui::IsKeyDown(ImGuiKey_W)) mPosition += mFront * vel;
		if (ImGui::IsKeyDown(ImGuiKey_S)) mPosition -= mFront * vel;
		if (ImGui::IsKeyDown(ImGuiKey_D)) mPosition += mRight * vel;
		if (ImGui::IsKeyDown(ImGuiKey_A)) mPosition -= mRight * vel;
		if (ImGui::IsKeyDown(ImGuiKey_E)) mPosition += mWorldUp * vel;
		if (ImGui::IsKeyDown(ImGuiKey_Q)) mPosition -= mWorldUp * vel;
	}
	else { // Orbit Mode
		bool altPressed = (glfwGetKey(window, GLFW_KEY_LEFT_ALT) == GLFW_PRESS);
		bool lmbPressed = (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);
		bool mmbPressed = (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS);

		// Start dragging
		if (altPressed && !mIsDragging && (lmbPressed || mmbPressed)) {
			mIsDragging = true;
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
			mFirstMouse = true;
		}

		// Handle dragging
		if (mIsDragging) {
			if (lmbPressed) {
				// Orbit rotation
				processMouseMovement(xPos, yPos);
			}
			else if (mmbPressed) {
				// Pan
				if (!mFirstMouse) {
					float xOffset = (float)(xPos - mLastX) * 0.01f * mDistance;
					float yOffset = (float)(yPos - mLastY) * 0.01f * mDistance;
					mTarget -= mRight * xOffset;
					mTarget += mUp * yOffset;
				}
				mLastX = xPos;
				mLastY = yPos;
				if (mFirstMouse) mFirstMouse = false;
			}
		}

		// Stop dragging
		if (mIsDragging && (!altPressed || (!lmbPressed && !mmbPressed))) {
			mIsDragging = false;
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
		}
	}
}

//void Camera::Focus(const glm::vec3& newTarget) {
//	mTarget = newTarget;
//	mCurrentMode = CameraMode::Orbit;
//	mDistance = glm::length(mPosition - mTarget);
//
//	mFront = glm::normalize(mTarget - mPosition);
//	mRight = glm::normalize(glm::cross(mFront, mWorldUp));
//	mUp = glm::normalize(glm::cross(mRight, mFront));
//}

bool Camera::IsInFlyMode() const {
	return mCurrentMode == CameraMode::Fly;
}

bool Camera::IsDragging() const {
	return mIsDragging;
}

void Camera::ProcessMouseScroll(double yoffset) {
	if (mCurrentMode == CameraMode::Fly) {
		mMovementSpeed += (float)yoffset * mZoomSensitivity;
		mMovementSpeed = glm::max(mMovementSpeed, 0.1f);
	}
	else {
		mDistance -= (float)yoffset * mZoomSensitivity;
		mDistance = glm::clamp(mDistance, 1.0f, 100.0f);
	}
}

void Camera::processMouseMovement(double xpos, double ypos) {
	if (mFirstMouse) {
		mLastX = xpos;
		mLastY = ypos;
		mFirstMouse = false;
		return;
	}

	double xOffset = xpos - mLastX;
	double yOffset = mLastY - ypos; // Y-coordinates inverted

	mLastX = xpos;
	mLastY = ypos;

	if (mCurrentMode == CameraMode::Orbit) {
		xOffset *= mOrbitMouseSensitivity;
		yOffset *= mOrbitMouseSensitivity;

		// Orbit rotation with quaternions
		glm::quat yawRotation = glm::angleAxis(glm::radians((float)-xOffset), mWorldUp);
		glm::quat pitchRotation = glm::angleAxis(glm::radians((float)yOffset), mRight);

		glm::quat orientationChange = pitchRotation * yawRotation;

		mFront = glm::normalize(glm::rotate(orientationChange, mFront));
		mRight = glm::normalize(glm::cross(mFront, mWorldUp));
		mUp = glm::normalize(glm::cross(mRight, mFront));


	}
	else { // Fly Mode
		xOffset *= mFlyMouseSensitivity;
		yOffset *= mFlyMouseSensitivity;

		mYaw -= (float)xOffset;
		mPitch += (float)yOffset;

		// Clamp pitch
		if (mPitch > 89.0f) mPitch = 89.0f;
		if (mPitch < -89.0f) mPitch = -89.0f;

		// Recalculate vectors
		glm::vec3 front;
		front.x = cos(glm::radians(mYaw)) * cos(glm::radians(mPitch));
		front.y = sin(glm::radians(mYaw)) * cos(glm::radians(mPitch));
		front.z = sin(glm::radians(mPitch));
		mFront = glm::normalize(front);

		mRight = glm::normalize(glm::cross(mFront, mWorldUp));
		mUp = glm::normalize(glm::cross(mRight, mFront));
	}
}

/*


*/