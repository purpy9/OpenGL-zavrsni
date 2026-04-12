#include "CreateEntityCommand.h"

#include "../Assets/AssetManager.h"
#include "../ECS/Stage.h"
#include "../ECS/Entity.h"
#include "../ECS/TransformModule.h"
#include "../Engine/TypeMeta.h"
#include "../Engine/Logger.h"

#include <glaze/glaze.hpp>
#include <algorithm> // <-- For std::remove

CreateEntityCommand::CreateEntityCommand(Stage& stage, AssetManager& assetManager, std::vector<EntityID>& selectedEntities, EntityID entityID)
    : m_stage(stage), m_assetManager(assetManager), m_selectedEntities(selectedEntities), m_entityID(entityID) {
}

void CreateEntityCommand::Execute() {
    if (m_firstRun) {
        // 1. First run: capture the baseline state
        Entity* entity = m_stage.GetEntity(m_entityID);
        if (entity) {
            EntityDTO dto;
            dto.name = entity->GetName();
            if (auto* t = entity->GetModule<TransformModule>()) {
                dto.transform = TransformDTO{ t->GetPosition(), t->GetRotation(), t->GetScale(), t->Parent };
            }

            // Explicit error check for Glaze
            auto err = glz::write_json(dto, m_serializedData);
            if (err) MANGO_CORE_ERROR << "Failed to serialize new entity!";
        }
        m_firstRun = false;
        return;
    }

    // 2. REDO LOGIC: Recreate the entity
    if (m_serializedData.empty()) {
        MANGO_CORE_ERROR << "Redo aborted: Serialized data is empty!";
        return;
    }

    EntityDTO dto;
    auto err = glz::read_json(dto, m_serializedData);

    if (!err) { // If there is NO error reading the JSON
        Entity* entity = m_stage.CreateEntity(dto.name);
        m_entityID = entity->GetId(); // Update ID just in case the Stage changed it!

        if (dto.transform) {
            auto* t = entity->GetModule<TransformModule>();
            t->SetPosition(dto.transform->position);
            t->SetRotation(dto.transform->rotation);
            t->SetScale(dto.transform->scale);
        }
        MANGO_CORE_TRACE << "Redo: Recreated Entity " << m_entityID;
    }
    else {
        MANGO_CORE_ERROR << "Redo Failed: Glaze could not parse the entity JSON.";
    }
}

void CreateEntityCommand::Undo() {
    // 1. Cure the Silent Fail: Remove the entity from the Editor's selection list before destroying it!
    m_selectedEntities.erase(std::remove(m_selectedEntities.begin(), m_selectedEntities.end(), m_entityID), m_selectedEntities.end());

    // 2. Destroy it
    m_stage.DeleteEntity(m_entityID);
    MANGO_CORE_TRACE << "Undo: Deleted Entity " << m_entityID;
}