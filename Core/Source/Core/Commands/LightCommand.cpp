#include "LightCommand.h"

#include "../ECS/Stage.h"
#include "../ECS/Entity.h"

LightCommand::LightCommand(Stage& stage, EntityID entityID, const LightModule& oldData, const LightModule& newData)
    : m_stage(stage), m_entityID(entityID), m_oldData(oldData), m_newData(newData) {
}

void LightCommand::Execute() {
    Entity* entity = m_stage.GetEntity(m_entityID);
    if (entity) {
        if (auto* light = entity->GetModule<LightModule>()) {
            *light = m_newData; // Memory copy the entire struct!
        }
    }
}

void LightCommand::Undo() {
    Entity* entity = m_stage.GetEntity(m_entityID);
    if (entity) {
        if (auto* light = entity->GetModule<LightModule>()) {
            *light = m_oldData; // Restore the old struct!
        }
    }
}