#include "TransformProcess.h"
#include "Stage.h"
#include "Entity.h"
#include "TransformModule.h"

void TransformProcess::Update(Stage& stage, float deltaTime) {
	const glm::mat4 identityMatrix = glm::mat4(1.0f);
	for (EntityID rootId : stage.GetRootEntities()) {
		updateEntity(stage, rootId, identityMatrix);
	}
}

void TransformProcess::updateEntity(Stage& stage, EntityID entityId, const glm::mat4& parentMatrix) {
	Entity* entity = stage.GetEntity(entityId);
	if (!entity) return;

	auto* transform = entity->GetModule<TransformModule>();
	if (!transform) return;

	transform->WorldMatrix = parentMatrix * transform->GetLocalMatrix();

	for (EntityID childId : transform->children) {
		updateEntity(stage, childId, transform->WorldMatrix);
	}
}