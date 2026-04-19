#include "ScriptGlue.h"
#include "../ECS/TransformModule.h"
#include "../ECS/RigidBodyModule.h"
#include "../Engine/Logger.h"
#include <glfw3.h>

void ScriptGlue::Register(sol::state& lua) {
    // ==========================================
    // 1. MATH
    // ==========================================
    lua.new_usertype<glm::vec3>("Vector3",
        sol::constructors<glm::vec3(), glm::vec3(float, float, float)>(),
        "x", &glm::vec3::x,
        "y", &glm::vec3::y,
        "z", &glm::vec3::z
    );

    // ==========================================
    // 2. ENGINE SYSTEMS
    // ==========================================

    // Logger
    lua.set_function("Log", [](const std::string& msg) {
        MANGO_CORE_INFO << "[Lua] " << msg;
        });

    // Time
    sol::table timeTable = lua.create_table();
    timeTable["GetElapsed"] = []() { return (float)glfwGetTime(); };
    lua["Time"] = timeTable;

    // Input
    sol::table inputTable = lua.create_table();
    inputTable["IsKeyPressed"] = [](int keycode) {
        GLFWwindow* window = glfwGetCurrentContext();
        if (!window) return false;
        return glfwGetKey(window, keycode) == GLFW_PRESS;
        };
    lua["Input"] = inputTable;

    // Keyboard Enum
    lua.new_enum("Key",
        "W", GLFW_KEY_W, "A", GLFW_KEY_A, "S", GLFW_KEY_S, "D", GLFW_KEY_D,
        "Space", GLFW_KEY_SPACE, "Escape", GLFW_KEY_ESCAPE
    );

    // ==========================================
    // 3. ECS COMPONENTS (Public Properties)
    // ==========================================

    lua.new_usertype<TransformModule>("Transform",
        "position", sol::property(
            [](TransformModule& t) { return t.GetPosition(); },
            [](TransformModule& t, const glm::vec3& pos) { t.SetPosition(pos); }
        ),
        "scale", sol::property(
            [](TransformModule& t) { return t.GetScale(); },
            [](TransformModule& t, const glm::vec3& scale) { t.SetScale(scale); }
        ),
        "rotation", sol::property(
            // GETTER: Convert C++ Quat to Lua Vector3 (Euler Degrees)
            [](TransformModule& t) {
                return glm::degrees(glm::eulerAngles(t.GetRotation()));
            },
            // SETTER: Convert Lua Vector3 (Euler Degrees) back to C++ Quat
            [](TransformModule& t, const glm::vec3& rot) {
                t.SetRotation(glm::quat(glm::radians(rot)));
            }
        )
    );

    lua.new_usertype<RigidBodyModule>("RigidBody",
        "mass", &RigidBodyModule::mass,
        "friction", &RigidBodyModule::friction,
        "velocity", &RigidBodyModule::velocity,
        "appliedForce", &RigidBodyModule::appliedForce
    );

    // ==========================================
    // 4. ENTITY API
    // ==========================================

    lua.new_usertype<LuaEntity>("Entity",
        "GetID", &LuaEntity::GetID,

        "GetName", [](LuaEntity& e) {
            return e.GetStage()->GetEntity(e.GetID())->GetName();
        },

        "Find", [](LuaEntity& caller, const std::string& name) {
            if (!caller.IsValid()) return LuaEntity(INVALID_ENTITY_ID, nullptr);
            Stage* stage = caller.GetStage();
            for (auto& [id, ent] : stage->GetEntities()) {
                if (ent->GetName() == name) {
                    return LuaEntity(id, stage);
                }
            }
            return LuaEntity(INVALID_ENTITY_ID, nullptr);
        },

        // Component Getters (Returns C++ pointers so Lua can modify them directly)
        "GetTransform", [](LuaEntity& e) -> TransformModule* {
            return e.GetStage()->GetEntity(e.GetID())->GetModule<TransformModule>();
        },

        "GetRigidBody", [](LuaEntity& e) -> RigidBodyModule* {
            return e.GetStage()->GetEntity(e.GetID())->GetModule<RigidBodyModule>();
        }
    );
}

//void ScriptGlue::Transform_SetPosition(LuaEntity& entity, float x, float y, float z) {
//    if (!entity.IsValid()) return;
//
//    if (auto* transform = entity.GetStage()->GetEntity(entity.GetID())->GetModule<TransformModule>()) {
//        transform->SetPosition(glm::vec3(x, y, z));
//    }
//    else {
//        MANGO_CORE_WARN << "Lua attempted to set position on an entity without a TransformModule!";
//    }
//}
//
//glm::vec3 ScriptGlue::Transform_GetPosition(LuaEntity& entity) {
//    if (!entity.IsValid()) return glm::vec3(0.0f);
//
//    if (auto* transform = entity.GetStage()->GetEntity(entity.GetID())->GetModule<TransformModule>()) {
//        return transform->GetPosition();
//    }
//    return glm::vec3(0.0f);
//}
//
//void ScriptGlue::Transform_SetRotation(LuaEntity& entity, float x, float y, float z) {
//    if (!entity.IsValid()) return;
//
//    if (auto* transform = entity.GetStage()->GetEntity(entity.GetID())->GetModule<TransformModule>()) {
//        transform->SetRotation(glm::vec3(x, y, z));
//    }
//    else {
//        MANGO_CORE_WARN << "Lua attempted to set position on an entity without a TransformModule!";
//    }
//}
//
//void ScriptGlue::RigidBody_SetVelocity(LuaEntity& entity, float x, float y, float z) {
//    if (!entity.IsValid()) return;
//    if (auto* rb = entity.GetStage()->GetEntity(entity.GetID())->GetModule<RigidBodyModule>()) {
//        // NOTE: Ensure you add 'glm::vec3 velocity' to RigidBodyModule if you haven't!
//        // rb->velocity = glm::vec3(x, y, z);
//    }
//}
//
//void ScriptGlue::RigidBody_AddForce(LuaEntity& entity, float x, float y, float z) {
//    if (!entity.IsValid()) return;
//    if (auto* rb = entity.GetStage()->GetEntity(entity.GetID())->GetModule<RigidBodyModule>()) {
//        // NOTE: Ensure you add 'glm::vec3 appliedForce' to RigidBodyModule if you haven't!
//        // rb->appliedForce += glm::vec3(x, y, z);
//    }
//}
//
//LuaEntity ScriptGlue::Stage_FindEntityByName(LuaEntity& caller, const std::string& name) {
//    if (!caller.IsValid()) return LuaEntity(INVALID_ENTITY_ID, nullptr);
//
//    Stage* stage = caller.GetStage();
//    for (auto& [id, ent] : stage->GetEntities()) {
//        if (ent->GetName() == name) {
//            return LuaEntity(id, stage);
//        }
//    }
//    return LuaEntity(INVALID_ENTITY_ID, nullptr); // Not found
//}