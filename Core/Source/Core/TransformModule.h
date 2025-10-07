#define GLM_ENABLE_EXPERIMENTAL

#ifndef TRANSFORMMODULE_H
#define TRANSFORMMODULE_H

#include "Module.h"
#include "Types.h"
#include <glm.hpp>
#include <gtc/quaternion.hpp>
#include <gtx/quaternion.hpp>
#include <gtc/matrix_transform.hpp>
#include <vector>

class TransformModule : public Module {
public:
	glm::vec3 Position = { 0.0f, 0.0f, 0.0f };
	glm::quat Rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
	glm::vec3 Scale = { 1.0f, 1.0f, 1.0f };

	EntityID Parent = INVALID_ENTITY_ID;
	std::vector<EntityID> children;

	glm::mat4 WorldMatrix = glm::mat4(1.0f);

	glm::mat4 GetLocalMatrix() const {
		return glm::translate(glm::mat4(1.0f), Position)
			* glm::toMat4(Rotation)
			* glm::scale(glm::mat4(1.0f), Scale);
	}
};

#endif