#include "TransformProcess.h"
#include "Stage.h"
#include "Entity.h"
#include "TransformModule.h"

void TransformProcess::Update(Stage& stage, float deltaTime) {
    // 1. Loop through all entities, but ONLY start the math for "Root" entities
    for (auto& [id, entity] : stage.GetEntities()) {
        auto* transform = entity->GetModule<TransformModule>();

        // If it has no parent, it is a Root!
        if (transform && transform->Parent == INVALID_ENTITY_ID) {
            // Give it an Identity Matrix (1.0) because it has no parent affecting it
            UpdateEntityTransform(stage, id, glm::mat4(1.0f), false);
        }
    }
}

void TransformProcess::UpdateEntityTransform(Stage& stage, EntityID entityId, const glm::mat4& parentWorldMatrix, bool forceUpdate) {
    Entity* entity = stage.GetEntity(entityId);
    if (!entity) return;

    auto* transform = entity->GetModule<TransformModule>();
    if (!transform) return;

    // If this object moved OR if its parent moved, we MUST recalculate!
    bool isDirtyThisFrame = transform->isDirty || forceUpdate;

    if (isDirtyThisFrame) {
        // A. Calculate Local Math
        glm::mat4 local = glm::mat4(1.0f);
        local = glm::translate(local, transform->GetPosition());
        local *= glm::mat4_cast(transform->GetRotation());
        local = glm::scale(local, transform->GetScale());
        transform->LocalMatrix = local;

        // B. Apply Parent's Math to get the final World Position
        transform->WorldMatrix = parentWorldMatrix * transform->LocalMatrix;

        // C. Clean the flag!
        transform->isDirty = false;
    }

    // 2. Now that this object is updated, cascade down to its children!
    for (EntityID childId : transform->Children) {
        // We pass 'isDirtyThisFrame' so the child knows if the parent forced an update
        UpdateEntityTransform(stage, childId, transform->WorldMatrix, isDirtyThisFrame);
    }
}