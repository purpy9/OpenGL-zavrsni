#ifndef COLLIDERMODULE_H
#define COLLIDERMODULE_H

#include "Module.h"
#include <glm.hpp>

struct BoxColliderModule : public Module {
	// The half-extents of the box (e.g., a 2x2x2 cube has half-extents of 1,1,1)
	glm::vec3 halfExtents = glm::vec3(0.5f, 0.5f, 0.5f);

	// Offset from the center of the entity
	glm::vec3 offset = glm::vec3(0.0f, 0.0f, 0.0f);
};

struct SphereColliderModule : public Module {
	float radius = 0.5f;
	glm::vec3 offset = glm::vec3(0.0f, 0.0f, 0.0f);
};

#endif // !COLLIDERMODULE_H