#include "Core/ECS/Stage.h"
#include "Core/ECS/Entity.h"
#include "Core/ECS/TransformModule.h"
#include "TransformProcess.h"

void TransformProcess::Update(Stage& stage, float deltaTime) {
    // Only get the roots (entities with no parent)
    std::vector<EntityID> roots = stage.GetRootEntities();

    for (EntityID rootId : roots) {
        UpdateHierarchyRecursively(stage, rootId, glm::mat4(1.0f), false);
    }
}

void TransformProcess::UpdateHierarchyRecursively(Stage& stage, EntityID entityId, const glm::mat4& parentWorld, bool parentDirty) {
    Entity* entity = stage.GetEntity(entityId);
    if (!entity) return;

    auto* transform = entity->GetModule<TransformModule>();
    if (!transform) return;

    // If the parent moved, the child MUST be recalculated
    bool isDirty = transform->isDirty || parentDirty;

    if (isDirty) {
        // 1. REBUILD LOCAL MATRIX (This is what was missing!)
        glm::mat4 local = glm::mat4(1.0f);
        local = glm::translate(local, transform->GetPosition());
        local *= glm::mat4_cast(transform->GetRotation());
        local = glm::scale(local, transform->GetScale());
        transform->LocalMatrix = local;

        // 2. Calculate World Matrix: Parent World * Local
        transform->WorldMatrix = parentWorld * transform->LocalMatrix;

        // 3. Clean the flag
        transform->isDirty = false;
    }

    // Recursively update all children
    for (EntityID childId : transform->Children) {
        UpdateHierarchyRecursively(stage, childId, transform->WorldMatrix, isDirty);
    }
}