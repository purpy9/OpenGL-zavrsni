#ifndef LIGHTMODULE_H
#define LIGHTMODULE_H

#include "Module.h"
#include <glm.hpp>

enum class LightType {
	Point,
	Directional,
	Spot
};

class LightModule : public Module {
public:
	LightType type = LightType::Point;

	glm::vec3 color = glm::vec3(1.0f, 1.0f, 1.0f);
	float intensity = 1.0f;

	float constant = 1.0f;
	float linear = 0.09f;
	float quadratic = 0.032f;

	glm::vec3 direction = glm::vec3(0.0f, -1.0f, 0.0f);
	float cutOff = 12.5f;
	float outerCutOff = 17.5f;

	bool enabled = true;
};

#endif