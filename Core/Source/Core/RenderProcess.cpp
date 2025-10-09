#include "RenderProcess.h"
#include "Stage.h"
#include "Entity.h"
#include "TransformModule.h"
#include "RenderModule.h"
#include "Material.h"
#include "Shader.h"
#include "Model.h"

void RenderProcess::Draw(Stage& stage, const glm::mat4& viewMatrix, const glm::mat4& projectionMatrix) {
	mViewMatrix = viewMatrix;
	mProjectionMatrix = projectionMatrix;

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

		//3. set material specific uniforms (colors, etc)
		shader->SetVec4("uColor", material->colorTint);
		//binding textures here in the future

		model->Draw(*shader);
	}
}