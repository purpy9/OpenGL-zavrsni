#ifndef MATERIAL_H
#define MATERIAL_H

#include "Shader.h"
#include <glm.hpp>
#include <memory>

struct Material {
	std::shared_ptr<Shader> shader = nullptr;
	glm::vec4 colorTint = glm::vec4(1.0f);
};

#endif