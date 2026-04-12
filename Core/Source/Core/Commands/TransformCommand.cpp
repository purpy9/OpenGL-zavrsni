#include "TransformCommand.h"
#include "Core/ECS/Stage.h"
#include "Core/ECS/Entity.h"
#include "Core/ECS/TransformModule.h"

TransformCommand::TransformCommand(Stage& stage, EntityID entityID,
	const TransformData& oldData, const TransformData& newData)
	: m_stage(stage), m_entityID(entityID), m_oldData(oldData), m_newData(newData) {}

void TransformCommand::Execute() {
	Entity* entity = m_stage.GetEntity(m_entityID);
	if (!entity) return;

	if (auto* transform = entity->GetModule<TransformModule>()) {
		transform->SetPosition(m_newData.position);
		transform->SetRotation(m_newData.rotation);
		transform->SetScale(m_newData.scale);
	}
}

void TransformCommand::Undo() {
	Entity* entity = m_stage.GetEntity(m_entityID);
	if (!entity) return;

	if (auto* transform = entity->GetModule<TransformModule>()) {
		transform->SetPosition(m_oldData.position);
		transform->SetRotation(m_oldData.rotation);
		transform->SetScale(m_oldData.scale);
	}
}