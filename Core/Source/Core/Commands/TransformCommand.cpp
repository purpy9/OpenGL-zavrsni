#include "TransformCommand.h"
#include "Core/ECS/Stage.h"
#include "Core/ECS/Entity.h"
#include "Core/ECS/TransformModule.h"

TransformCommand::TransformCommand(Stage& stage, const std::vector<TransformChange>& changes)
	: m_stage(stage), m_changes(changes) {
}

void TransformCommand::Execute() {
	for (const auto& change : m_changes) {
		Entity* entity = m_stage.GetEntity(change.entityID);
		if (!entity) continue;

		if (auto* transform = entity->GetModule<TransformModule>()) {
			transform->SetPosition(change.newData.position);
			transform->SetRotation(change.newData.rotation);
			transform->SetScale(change.newData.scale);
		}
	}
}

void TransformCommand::Undo() {
	for (const auto& change : m_changes) {
		Entity* entity = m_stage.GetEntity(change.entityID);
		if (!entity) continue;

		if (auto* transform = entity->GetModule<TransformModule>()) {
			transform->SetPosition(change.oldData.position);
			transform->SetRotation(change.oldData.rotation);
			transform->SetScale(change.oldData.scale);
		}
	}
}