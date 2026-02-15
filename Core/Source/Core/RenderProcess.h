#ifndef RENDERPROCESS_H
#define RENDERPROCESS_H

#include <glm.hpp>
#include <vector>
#include "LightModule.h"

class Stage;

struct PointLightData {
	glm::vec3 position;
	glm::vec3 color;
	float intensity;
	float constant;
	float linear;
	float quadratic;
};

class RenderProcess {
public:
	void Draw(Stage& stage, const glm::mat4& viewMatrix,
		const glm::mat4& projectionMatrix, const glm::vec3& cameraPos);

private:
	glm::mat4 mViewMatrix = glm::mat4(1.0f);
	glm::mat4 mProjectionMatrix = glm::mat4(1.0f);

	std::vector<PointLightData> CollectPointLights(Stage& stage);
	void SetLightUniforms(class Shader& shader, const std::vector<PointLightData>& lights, const glm::vec3& cameraPos);
};

#endif