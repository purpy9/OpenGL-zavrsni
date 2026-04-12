#ifndef PROJECTSETTINGS_H
#define PROJECTSETTINGS_H

#include <glm.hpp>
#include <glaze/glaze.hpp>
#include "TypeMeta.h"

struct PhysicsSettings {
	float fixedTimeStep = 1.0f / 60.0f;
	int maxSubSteps = 4;
	int collisionSteps = 1;
	glm::vec3 gravity = glm::vec3(0.0f, 0.0f, -9.81f);
};

struct GraphicsSettings {
	glm::vec3 ambientLight = glm::vec3(0.1, 0.1f, 0.1f);
	glm::vec3 clearColor = glm::vec3(0.2f, 0.2f, 0.2f);
	bool enableShadows = true;

	// --- NEW SKYBOX SETTINGS ---
	int skyboxType = 0; // 0 = Procedural, 1 = Cubemap
	unsigned int sunEntityID = 0; // 0 means invalid/none
	std::string cubemapAssetPath = "";
};

struct ProjectSettings {
	PhysicsSettings physics;
	GraphicsSettings graphics;
};

template <>
struct glz::meta<PhysicsSettings> {
	using T = PhysicsSettings;
	static constexpr auto value = object(
		"fixedTimeStep", &T::fixedTimeStep,
		"maxSubSteps", &T::maxSubSteps,
		"collisionSteps", &T::collisionSteps,
		"gravity", &T::gravity
	);
};

template <>
struct glz::meta<GraphicsSettings> {
	using T = GraphicsSettings;
	static constexpr auto value = object(
		"ambientLight", &T::ambientLight,
		"clearColor", &T::clearColor,
		"enableShadows", &T::enableShadows,
		"skyboxType", &T::skyboxType,
		"sunEntityID", &T::sunEntityID,
		"cubemapAssetPath", &T::cubemapAssetPath
	);
};

template <>
struct glz::meta<ProjectSettings> {
	using T = ProjectSettings;
	static constexpr auto value = object(
		"physics", &T::physics,
		"graphics", &T::graphics
	);
};

#endif // !PROJECTSETTINGS_H