#include "ScriptGlue.h"

#include "../ECS/TransformModule.h"
#include "../ECS/RigidBodyModule.h"
#include "../ECS/ColliderModule.h"
#include "../ECS/LightModule.h"
#include "../ECS/CameraModule.h"
#include "../ECS/AudioModules.h"
#include "../ECS/RenderModule.h"
#include "../Engine/Logger.h"

#include <glfw3.h>

bool ScriptGlue::s_IsGameFocused = false;

void ScriptGlue::SetGameFocused(bool focused) {
    s_IsGameFocused = focused;
}

void ScriptGlue::Register(sol::state& lua) {

    lua.new_usertype<glm::vec2>("Vector2",
        sol::constructors<glm::vec2(), glm::vec2(float, float)>(),
        "x", &glm::vec2::x, "y", &glm::vec2::y,
        sol::meta_function::addition, [](const glm::vec2& a, const glm::vec2& b) { return a + b; },
        sol::meta_function::subtraction, [](const glm::vec2& a, const glm::vec2& b) { return a - b; },
        sol::meta_function::multiplication, [](const glm::vec2& a, float b) { return a * b; }
    );

    lua.new_usertype<glm::vec3>("Vector3",
        sol::constructors<glm::vec3(), glm::vec3(float, float, float)>(),
        "x", &glm::vec3::x, "y", &glm::vec3::y, "z", &glm::vec3::z,
        sol::meta_function::addition, [](const glm::vec3& a, const glm::vec3& b) { return a + b; },
        sol::meta_function::subtraction, [](const glm::vec3& a, const glm::vec3& b) { return a - b; },
        sol::meta_function::multiplication, [](const glm::vec3& a, float b) { return a * b; }
    );

    lua.set_function("Log", [](const std::string& msg) {
        MANGO_CORE_INFO << "[Lua] " << msg;
        });

    sol::table inputTable = lua.create_table();

    inputTable.set_function("GetKey", [](int keycode) {
        if (!s_IsGameFocused) return false;
        GLFWwindow* window = glfwGetCurrentContext();
        if (!window) return false;
        return glfwGetKey(window, keycode) == GLFW_PRESS;
        });

    inputTable.set_function("GetMouseButton", [](int button) {
        if (!s_IsGameFocused) return false;
        GLFWwindow* window = glfwGetCurrentContext();
        if (!window) return false;
        return glfwGetMouseButton(window, button) == GLFW_PRESS;
        });

    lua["Input"] = inputTable;

    lua.new_usertype<LuaEntity>("Entity",
        "GetID", &LuaEntity::GetID,
        "IsValid", &LuaEntity::IsValid,

        "GetPosition", [](LuaEntity& e) {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            if (ent && ent->HasModule<TransformModule>())
                return ent->GetModule<TransformModule>()->GetPosition();
            return glm::vec3(0.0f);
        },

        "SetPosition", [](LuaEntity& e, glm::vec3 pos) {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            if (ent && ent->HasModule<TransformModule>())
                ent->GetModule<TransformModule>()->SetPosition(pos);
        },

        "Translate", [](LuaEntity& e, glm::vec3 translation) {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            if (ent && ent->HasModule<TransformModule>()) {
                auto t = ent->GetModule<TransformModule>();
                t->SetPosition(t->GetPosition() + translation);
            }
        },

        "GetRotation", [](LuaEntity& e) {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            if (ent && ent->HasModule<TransformModule>())
                return glm::degrees(glm::eulerAngles(ent->GetModule<TransformModule>()->GetRotation()));
            return glm::vec3(0.0f);
        },

        "SetRotation", [](LuaEntity& e, glm::vec3 eulerDegrees) {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            if (ent && ent->HasModule<TransformModule>())
                ent->GetModule<TransformModule>()->SetRotation(eulerDegrees);
        },

        "Rotate", [](LuaEntity& e, glm::vec3 eulerDegrees) {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            if (ent && ent->HasModule<TransformModule>()) {
                auto t = ent->GetModule<TransformModule>();
                glm::quat currentRot = t->GetRotation();
                glm::quat deltaRot = glm::quat(glm::radians(eulerDegrees));
                t->SetRotation(currentRot * deltaRot);
            }
        },

        "GetScale", [](LuaEntity& e) {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            if (ent && ent->HasModule<TransformModule>())
                return ent->GetModule<TransformModule>()->GetScale();
            return glm::vec3(1.0f);
        },

        "SetScale", [](LuaEntity& e, glm::vec3 scale) {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            if (ent && ent->HasModule<TransformModule>())
                ent->GetModule<TransformModule>()->SetScale(scale);
        },

        "AddForce", [](LuaEntity& e, glm::vec3 force) {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            if (ent && ent->HasModule<RigidBodyModule>()) {
                ent->GetModule<RigidBodyModule>()->AddForce(force);
            }
        },

        "AddImpulse", [](LuaEntity& e, glm::vec3 impulse) {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            if (ent && ent->HasModule<RigidBodyModule>()) {
                ent->GetModule<RigidBodyModule>()->AddImpulse(impulse);
            }
        },

        "SetVelocity", [](LuaEntity& e, glm::vec3 vel) {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            if (ent && ent->HasModule<RigidBodyModule>()) {
                ent->GetModule<RigidBodyModule>()->SetVelocity(vel);
            }
        },

        "GetVelocity", [](LuaEntity& e) {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            if (ent && ent->HasModule<RigidBodyModule>()) {
                return ent->GetModule<RigidBodyModule>()->velocity;
            }
            return glm::vec3(0.0f);
        },

        "HasTransform", [](LuaEntity& e) {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            return ent ? ent->HasModule<TransformModule>() : false;
        },

        "HasRigidBody", [](LuaEntity& e) {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            return ent ? ent->HasModule<RigidBodyModule>() : false;
        }
    );
}