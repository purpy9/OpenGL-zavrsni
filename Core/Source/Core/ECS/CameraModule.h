#ifndef CAMERAMODULE_H
#define CAMERAMODULE_H

#include "Module.h"
#include <glm.hpp>
#include <gtc/matrix_transform.hpp>

struct CameraModule : public Module {
	float fov = 45.0f;
	float nearPlane = 0.1f;
	float farPlane = 1000.0f;
	bool isPrimary = true;

	glm::mat4 GetProjection(float aspectRatio) const {
		return glm::perspective(glm::radians(fov), aspectRatio, nearPlane, farPlane);
	}
};

#endif // !CAMERAMODULE_H