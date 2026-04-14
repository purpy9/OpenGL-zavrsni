#define GLM_ENABLE_EXPERIMENTAL
#include "EditorCamera.h"
#include <glm.hpp>
#include <gtc/matrix_transform.hpp>
#include <gtc/quaternion.hpp>
#include <gtx/quaternion.hpp>
#include <imgui.h>

EditorCamera::EditorCamera(glm::vec3 position)
	: mPosition(position)
	, mWorldUp(0.0f, 0.0f, 1.0f)
	, mPivot(0.0f, 0.0f, 0.0f)
	, mYaw(45.0f)
	, mPitch(30.0f)
	, mOrbitSensitivity(0.3f)
	, mPanSensitivity(0.001f)
	, mZoomSensitivity(0.5f)
	, mFlyMovementSpeed(5.0f)
	, mFlyMouseSensitivity(0.1f)
	, mCurrentMode(EditorCameraMode::Orbit)
	, mIsAltPressed(false)
	, mIsRmbPressed(false)
	, mIsDragging(false)
	, mFirstMouse(true)
	, mLastX(0.0)
	, mLastY(0.0) {

	float yawRad = glm::radians(45.0f);
	float pitchRad = glm::radians(30.0f);

	mDistance = glm::length(mPosition - mPivot);

	mPosition.x = mPivot.x + mDistance * cos(pitchRad) * cos(yawRad);
	mPosition.y = mPivot.y + mDistance * cos(pitchRad) * sin(yawRad);
	mPosition.z = mPivot.z + mDistance * sin(pitchRad);

	mFront = glm::normalize(mPivot - mPosition);

	mRight = glm::normalize(glm::cross(mFront, mWorldUp));
	mUp = glm::normalize(glm::cross(mRight, mFront));

	// Derive yaw/pitch from the actual front vector so fly mode starts
	// pointing the same direction as orbit mode.
	// (The constructor's 45/30 values are position-from-pivot angles,
	//  which are 180 degrees opposite to the front-vector angles that
	//  processFlyRotation expects — this was causing the snap-to-up bug.)
	float horizontalLength = std::sqrt(mFront.x * mFront.x + mFront.y * mFront.y);
	mYaw = glm::degrees(std::atan2(mFront.y, mFront.x));
	mPitch = glm::degrees(std::atan2(mFront.z, horizontalLength));
}

void EditorCamera::updateCameraVectors() {
	mRight = glm::normalize(glm::cross(mFront, mWorldUp));
	mUp = glm::normalize(glm::cross(mRight, mFront));
}

glm::mat4 EditorCamera::GetViewMatrix() const {
	return glm::lookAt(mPosition, mPosition + mFront, mUp);
}

glm::vec3 EditorCamera::GetPosition() const {
	return mPosition;
}

void EditorCamera::calculatePositionFromPivot() {
	mPosition = mPivot - mFront * mDistance;
}

void EditorCamera::UpdateInput(GLFWwindow* window, float deltaTime, bool viewportHovered, bool forceAbort) {
	// 1. If the Gizmo takes over, instantly kill the camera movement
	if (forceAbort) {
		if (mIsDragging || mCurrentMode == EditorCameraMode::Fly) {
			mCurrentMode = EditorCameraMode::Orbit;
			mIsDragging = false;
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
		}
		mIsRmbPressed = false;
		mIsAltPressed = false;
		return;
	}

	bool altPressed = (glfwGetKey(window, GLFW_KEY_LEFT_ALT) == GLFW_PRESS ||
		glfwGetKey(window, GLFW_KEY_RIGHT_ALT) == GLFW_PRESS);
	bool rmbPressed = (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS);
	bool lmbPressed = (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);
	bool mmbPressed = (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS);

	// 2. THE FIX: If we are not currently dragging/flying, AND the mouse is outside the viewport, 
	// completely ignore any new mouse clicks!
	if (!mIsDragging && !mIsRmbPressed && !viewportHovered) {
		mIsAltPressed = altPressed;
		return;
	}

	// 3. Otherwise, process camera inputs as normal...
	double xPos, yPos;
	glfwGetCursorPos(window, &xPos, &yPos);

	// ORBIT MODE: Alt + LMB or Alt + MMB
	if (altPressed && (lmbPressed || mmbPressed)) {
		if (!mIsDragging) {
			mIsDragging = true;
			mCurrentMode = EditorCameraMode::Orbit;
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
			mFirstMouse = true;
		}

		if (lmbPressed) {
			// Orbit/Tumble
			if (!mFirstMouse) {
				double xOffset = xPos - mLastX;
				double yOffset = mLastY - yPos;
				processOrbitRotation(xOffset, yOffset);
			}
		}
		else if (mmbPressed) {
			// Pan
			if (!mFirstMouse) {
				double xOffset = xPos - mLastX;
				double yOffset = yPos - mLastY;
				processPan(xOffset, yOffset);
			}
		}

		mLastX = xPos;
		mLastY = yPos;
		if (mFirstMouse) mFirstMouse = false;

		mIsAltPressed = true;
	}
	// FLY MODE: RMB (only if Alt is NOT pressed)
	else if (rmbPressed && !altPressed) {
		if (!mIsRmbPressed) {
			mCurrentMode = EditorCameraMode::Fly;
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
			mFirstMouse = true;

			glfwGetCursorPos(window, &mLastX, &mLastY);
		}

		processFlyRotation(xPos, yPos);
		processFlyMovement(window, deltaTime);

		mIsRmbPressed = true;
	}
	// Exit dragging/flying
	else {
		if (mIsDragging || mIsRmbPressed) {
			if (mCurrentMode == EditorCameraMode::Fly) {
				mPivot = mPosition + mFront * mDistance;
			}

			mIsDragging = false;
			mIsRmbPressed = false;
			mCurrentMode = EditorCameraMode::Orbit;

			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
		}
		mIsAltPressed = altPressed;
	}
}

void EditorCamera::processOrbitRotation(double xOffset, double yOffset) {
	// Maya-style tumble implementation
	float azimuth = static_cast<float>(xOffset) * mOrbitSensitivity;
	float elevation = static_cast<float>(yOffset) * mOrbitSensitivity;

	// Current view matrix
	glm::mat4 viewMatrix = GetViewMatrix();

	// Azimuth rotation around world up axis centered at pivot
	glm::mat4 azimuthRot = glm::translate(glm::mat4(1.0f), mPivot) *
		glm::rotate(glm::mat4(1.0f), glm::radians(azimuth), mWorldUp) *
		glm::translate(glm::mat4(1.0f), -mPivot);

	// Transform pivot to view space for elevation rotation
	glm::vec3 pivotViewSpace = glm::vec3(viewMatrix * glm::vec4(mPivot, 1.0f));

	// Elevation rotation around view-space X axis centered at pivot
	glm::mat4 elevationRot = glm::translate(glm::mat4(1.0f), pivotViewSpace) *
		glm::rotate(glm::mat4(1.0f), glm::radians(elevation), glm::vec3(1.0f, 0.0f, 0.0f)) *
		glm::translate(glm::mat4(1.0f), -pivotViewSpace);

	// Combine rotations
	glm::mat4 newViewMatrix = elevationRot * viewMatrix * azimuthRot;

	// Extract new orientation and position
	glm::mat4 viewToWorld = glm::inverse(newViewMatrix);

	mFront = -glm::normalize(glm::vec3(viewToWorld[2]));
	mRight = glm::normalize(glm::vec3(viewToWorld[0]));
	mUp = glm::normalize(glm::vec3(viewToWorld[1]));
	mPosition = glm::vec3(viewToWorld[3]);

	// Update distance
	mDistance = glm::length(mPosition - mPivot);

	// FIXED: Update yaw and pitch continuously to keep them in sync with orbit orientation
	// This prevents teleporting when switching to fly mode
	float horizontalLength = sqrt(mFront.x * mFront.x + mFront.y * mFront.y);
	mYaw = glm::degrees(atan2(mFront.y, mFront.x));
	mPitch = glm::degrees(atan2(mFront.z, horizontalLength));
}

void EditorCamera::processPan(double xOffset, double yOffset) {
	float panScale = mDistance * mPanSensitivity;

	glm::vec3 horizontalMovement = mRight * static_cast<float>(-xOffset) * panScale;
	glm::vec3 verticalMovement = mUp * static_cast<float>(yOffset) * panScale;

	glm::vec3 totalMovement = horizontalMovement + verticalMovement;

	mPosition += totalMovement;
	mPivot += totalMovement;
}

void EditorCamera::processFlyRotation(double xPos, double yPos) {
	if (mFirstMouse) {
		mLastX = xPos;
		mLastY = yPos;
		mFirstMouse = false;
		return;
	}

	double xOffset = xPos - mLastX;
	double yOffset = mLastY - yPos;

	mLastX = xPos;
	mLastY = yPos;

	xOffset *= mFlyMouseSensitivity;
	yOffset *= mFlyMouseSensitivity;

	mYaw -= static_cast<float>(xOffset);
	mPitch += static_cast<float>(yOffset);

	// Clamp pitch to prevent gimbal lock
	if (mPitch > 89.0f) mPitch = 89.0f;
	if (mPitch < -89.0f) mPitch = -89.0f;

	// Calculate new front vector
	glm::vec3 front;
	front.x = cos(glm::radians(mYaw)) * cos(glm::radians(mPitch));
	front.y = sin(glm::radians(mYaw)) * cos(glm::radians(mPitch));
	front.z = sin(glm::radians(mPitch));
	mFront = glm::normalize(front);

	updateCameraVectors();
}

void EditorCamera::processFlyMovement(GLFWwindow* window, float deltaTime) {
	float velocity = mFlyMovementSpeed * deltaTime;

	// Speed modifiers
	if (ImGui::IsKeyDown(ImGuiKey_LeftShift)) {
		velocity *= 3.0f;
	}
	if (ImGui::IsKeyDown(ImGuiKey_LeftCtrl)) {
		velocity *= 0.2f;
	}

	// Movement
	if (ImGui::IsKeyDown(ImGuiKey_W)) mPosition += mFront * velocity;
	if (ImGui::IsKeyDown(ImGuiKey_S)) mPosition -= mFront * velocity;
	if (ImGui::IsKeyDown(ImGuiKey_D)) mPosition += mRight * velocity;
	if (ImGui::IsKeyDown(ImGuiKey_A)) mPosition -= mRight * velocity;
	if (ImGui::IsKeyDown(ImGuiKey_E)) mPosition += mWorldUp * velocity;
	if (ImGui::IsKeyDown(ImGuiKey_Q)) mPosition -= mWorldUp * velocity;
}

void EditorCamera::ProcessMouseScroll(double yoffset, bool altPressed) {
	if (mCurrentMode == EditorCameraMode::Fly) {
		mFlyMovementSpeed += static_cast<float>(yoffset) * 0.5f;
		mFlyMovementSpeed = glm::max(mFlyMovementSpeed, 0.1f);
	}
	else if (altPressed || mIsAltPressed) {
		float zoomAmount = static_cast<float>(yoffset) * mZoomSensitivity;
		mDistance -= zoomAmount;
		mDistance = glm::clamp(mDistance, 0.5f, 500.0f);

		calculatePositionFromPivot();
	}
}

bool EditorCamera::IsInFlyMode() const {
	return mCurrentMode == EditorCameraMode::Fly;
}

bool EditorCamera::IsDragging() const {
	return mIsDragging;
}