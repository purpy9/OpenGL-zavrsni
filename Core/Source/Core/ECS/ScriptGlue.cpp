#include "ScriptGlue.h"
#include "../ECS/TransformModule.h" // Include your actual Transform component
#include "../Engine/Logger.h"

void ScriptGlue::Register(sol::state& lua) {
    // 1. Bind Math Vectors
    lua.new_usertype<glm::vec3>("Vector3",
        sol::constructors<glm::vec3(), glm::vec3(float, float, float)>(),
        "x", &glm::vec3::x,
        "y", &glm::vec3::y,
        "z", &glm::vec3::z
    );

    // 2. Bind the Entity Wrapper
    lua.new_usertype<LuaEntity>("Entity",
        "GetID", &LuaEntity::GetID,
        "SetPosition", &ScriptGlue::Transform_SetPosition,
        "GetPosition", &ScriptGlue::Transform_GetPosition,
        "SetRotation", &ScriptGlue::Transform_SetRotation
    );
}

void ScriptGlue::Transform_SetPosition(LuaEntity& entity, float x, float y, float z) {
    if (!entity.IsValid()) return;

    if (auto* transform = entity.GetStage()->GetEntity(entity.GetID())->GetModule<TransformModule>()) {
        transform->SetPosition(glm::vec3(x, y, z));
    }
    else {
        MANGO_CORE_WARN << "Lua attempted to set position on an entity without a TransformModule!";
    }
}

glm::vec3 ScriptGlue::Transform_GetPosition(LuaEntity& entity) {
    if (!entity.IsValid()) return glm::vec3(0.0f);

    if (auto* transform = entity.GetStage()->GetEntity(entity.GetID())->GetModule<TransformModule>()) {
        return transform->GetPosition();
    }
    return glm::vec3(0.0f);
}

void ScriptGlue::Transform_SetRotation(LuaEntity& entity, float x, float y, float z) {
    if (!entity.IsValid()) return;

    if (auto* transform = entity.GetStage()->GetEntity(entity.GetID())->GetModule<TransformModule>()) {
        transform->SetRotation(glm::vec3(x, y, z));
    }
    else {
        MANGO_CORE_WARN << "Lua attempted to set position on an entity without a TransformModule!";
    }
}