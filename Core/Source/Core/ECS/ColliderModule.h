#ifndef COLLIDERMODULE_H
#define COLLIDERMODULE_H

#include "Module.h"
#include <glm.hpp>

struct BoxColliderModule : public Module {
	glm::vec3 halfExtents = glm::vec3(0.5f, 0.5f, 0.5f);
	glm::vec3 offset = glm::vec3(0.0f, 0.0f, 0.0f);
};

struct SphereColliderModule : public Module {
	float radius = 0.5f;
	glm::vec3 offset = glm::vec3(0.0f, 0.0f, 0.0f);
};

struct CapsuleColliderModule : public Module {
	float radius = 0.5f;
	float halfHeight = 1.0f;
	glm::vec3 offset = glm::vec3(0.0f);
	bool isHorizontal = false;
};

#endif // !COLLIDERMODULE_H