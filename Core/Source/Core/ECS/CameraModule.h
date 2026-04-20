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

    // NEW: Gets the view matrix directly from the entity's Transform World Matrix
    glm::mat4 GetViewMatrix(const glm::mat4& transformWorldMatrix) const {
        return glm::inverse(transformWorldMatrix);
    }
};

#endif // !CAMERAMODULE_H