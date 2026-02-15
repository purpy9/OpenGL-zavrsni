#include "RenderProcess.h"
#include "Stage.h"
#include "Entity.h"
#include "TransformModule.h"
#include "RenderModule.h"
#include "LightModule.h"
#include "Material.h"
#include "Shader.h"
#include "Model.h"

std::vector<PointLightData> RenderProcess::CollectPointLights(Stage& stage) {
	std::vector<PointLightData> lights;

	for (auto& [id, entity] : stage.GetEntities()) {
		auto* lightModule = entity->GetModule<LightModule>();
		if (!lightModule || !lightModule->enabled || lightModule->type != LightType::Point) {
			continue;
		}

		auto* transform = entity->GetModule<TransformModule>();
		if (!transform) continue;

		PointLightData light;
		light.position = glm::vec3(transform->WorldMatrix[3]);
		light.color = lightModule->color;
		light.intensity = lightModule->intensity;
		light.constant = lightModule->constant;
		light.linear = lightModule->linear;
		light.quadratic = lightModule->quadratic;

		lights.push_back(light);
	}

	return lights;
}

void RenderProcess::SetLightUniforms(Shader& shader, const std::vector<PointLightData>& lights, const glm::vec3& cameraPos) {
	// Set number of lights
	int numLights = static_cast<int>(lights.size());
	shader.SetInt("uNumPointLights", numLights);

	// Set camera position for specular calculations
	shader.SetVec3("uViewPos", cameraPos);

	// Set each light's properties
	for (int i = 0; i < numLights && i < 8; ++i) {  // Limit to 8 lights
		std::string base = "uPointLights[" + std::to_string(i) + "]";

		shader.SetVec3(base + ".position", lights[i].position);
		shader.SetVec3(base + ".color", lights[i].color);
		shader.SetFloat(base + ".intensity", lights[i].intensity);
		shader.SetFloat(base + ".constant", lights[i].constant);
		shader.SetFloat(base + ".linear", lights[i].linear);
		shader.SetFloat(base + ".quadratic", lights[i].quadratic);
	}
}

void RenderProcess::Draw(Stage& stage, const glm::mat4& viewMatrix, const glm::mat4& projectionMatrix, const glm::vec3& cameraPos) {
	mViewMatrix = viewMatrix;
	mProjectionMatrix = projectionMatrix;

	// Collect all point lights in the scene
	std::vector<PointLightData> pointLights = CollectPointLights(stage);

	for (auto& [id, entity] : stage.GetEntities()) {
		auto* transform = entity->GetModule<TransformModule>();
		auto* render = entity->GetModule<RenderModule>();

		if (!transform || !render || !render->visible || !render->model || !render->material) {
			continue;
		}

		auto& material = render->material;
		auto& model = render->model;
		auto& shader = material->shader;

		if (!shader) continue;

		//1. bind the shader program
		shader->Use();

		//2. set engine uniforms
		glm::mat4 modelMatrix = transform->WorldMatrix;
		glm::mat4 mvp = mProjectionMatrix * mViewMatrix * modelMatrix;

		shader->SetMat4("uMVP", mvp);
		shader->SetMat4("uModelMatrix", modelMatrix);

		//3. set lighting uniforms
		SetLightUniforms(*shader, pointLights, cameraPos);

		//4. bind material (sets all uniforms and textures)
		material->Bind();

		model->Draw(*shader);
	}
}