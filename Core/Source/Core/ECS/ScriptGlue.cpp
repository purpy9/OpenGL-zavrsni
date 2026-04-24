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
void ScriptGlue::SetGameFocused(bool focused) { s_IsGameFocused = focused; }

void ScriptGlue::Register(sol::state& lua) {
    // 1. MATH
    lua.new_usertype<glm::vec2>("Vector2",
        sol::constructors<glm::vec2(), glm::vec2(float, float)>(),
        "x", &glm::vec2::x, "y", &glm::vec2::y,
        "Normalized", [](const glm::vec2& v) {
            float len = glm::length(v);
            return len > 0.0001f ? v / len : glm::vec2(0.0f);
        },
        "Length", [](const glm::vec2& v) { return glm::length(v); }
    );

    lua.new_usertype<glm::vec3>("Vector3",
        sol::constructors<glm::vec3(), glm::vec3(float, float, float)>(),
        "x", &glm::vec3::x, "y", &glm::vec3::y, "z", &glm::vec3::z,
        "Normalized", [](const glm::vec3& v) {
            float len = glm::length(v);
            return len > 0.0001f ? v / len : glm::vec3(0.0f);
        },
        "Length", [](const glm::vec3& v) { return glm::length(v); }
    );

    // 2. ENGINE SYSTEMS
    lua.set_function("Log", [](const std::string& msg) { MANGO_CORE_INFO << "[Lua] " << msg; });

    sol::table timeTable = lua.create_table();
    timeTable["GetElapsed"] = []() { return (float)glfwGetTime(); };
    lua["Time"] = timeTable;

    sol::table inputTable = lua.create_table();
    inputTable["IsKeyPressed"] = [](int keycode) {
        if (!ScriptGlue::s_IsGameFocused) return false;

        GLFWwindow* window = glfwGetCurrentContext();
        if (!window) return false;
        return glfwGetKey(window, keycode) == GLFW_PRESS;
        };
    lua["Input"] = inputTable;

    lua.new_enum("Key", "W", GLFW_KEY_W, "A", GLFW_KEY_A, "S", GLFW_KEY_S, "D", GLFW_KEY_D, "Space", GLFW_KEY_SPACE, "Escape", GLFW_KEY_ESCAPE);
    lua.new_enum("MotionType", "Static", MotionType::Static, "Kinematic", MotionType::Kinematic, "Dynamic", MotionType::Dynamic);
    lua.new_enum("LightType",
        "Directional", LightType::Directional,
        "Point", LightType::Point,
        "Spot", LightType::Spot
    );

    // 3. ECS COMPONENTS
    lua.new_usertype<TransformModule>("Transform",
        "position", sol::property([](TransformModule& t) { return t.GetPosition(); }, [](TransformModule& t, const glm::vec3& pos) { t.SetPosition(pos); }),
        "scale", sol::property([](TransformModule& t) { return t.GetScale(); }, [](TransformModule& t, const glm::vec3& scale) { t.SetScale(scale); }),
        "rotation", sol::property([](TransformModule& t) { return glm::degrees(glm::eulerAngles(t.GetRotation())); }, [](TransformModule& t, const glm::vec3& rot) { t.SetRotation(glm::quat(glm::radians(rot))); })
    );

    lua.new_usertype<RigidBodyModule>("RigidBody",
        "mass", &RigidBodyModule::mass, "friction", &RigidBodyModule::friction, "restitution", &RigidBodyModule::restitution,
        "velocity", &RigidBodyModule::velocity, "appliedForce", &RigidBodyModule::appliedForce,
        "motionType", &RigidBodyModule::motionType, "useCCD", &RigidBodyModule::useCCD,
        "freezeRotX", &RigidBodyModule::freezeRotX,
        "freezeRotY", &RigidBodyModule::freezeRotY,
        "freezeRotZ", &RigidBodyModule::freezeRotZ
    );

    lua.new_usertype<BoxColliderModule>("BoxCollider", "offset", &BoxColliderModule::offset, "halfExtents", &BoxColliderModule::halfExtents, "isSensor", &BoxColliderModule::isSensor);
    lua.new_usertype<SphereColliderModule>("SphereCollider", "offset", &SphereColliderModule::offset, "radius", &SphereColliderModule::radius, "isSensor", &SphereColliderModule::isSensor);
    lua.new_usertype<CapsuleColliderModule>("CapsuleCollider", "offset", &CapsuleColliderModule::offset, "radius", &CapsuleColliderModule::radius, "halfHeight", &CapsuleColliderModule::halfHeight, "isHorizontal", &CapsuleColliderModule::isHorizontal, "isSensor", &CapsuleColliderModule::isSensor);

    lua.new_usertype<LightModule>("Light",
        "type", &LightModule::type, "color", &LightModule::color, "intensity", &LightModule::intensity,
        "enabled", &LightModule::enabled, "castShadows", &LightModule::castShadows, "radius", &LightModule::radius
    );

    lua.new_usertype<CameraModule>("Camera",
        "fov", &CameraModule::fov, "nearPlane", &CameraModule::nearPlane,
        "farPlane", &CameraModule::farPlane, "isPrimary", &CameraModule::isPrimary
    );

    lua.new_usertype<AudioSourceModule>("AudioSource",
        "volume", &AudioSourceModule::volume, "pitch", &AudioSourceModule::pitch,
        "loop", &AudioSourceModule::loop, "playOnAwake", &AudioSourceModule::playOnAwake,
        "isSpatial", &AudioSourceModule::isSpatial
    );

    // 4. ENTITY API
    lua.new_usertype<LuaEntity>("Entity",
        "GetID", &LuaEntity::GetID,
        "GetName", [](LuaEntity& e) { return e.GetStage()->GetEntity(e.GetID())->GetName(); },
        "Find", [](LuaEntity& caller, const std::string& name) {
            if (!caller.IsValid()) return LuaEntity(INVALID_ENTITY_ID, nullptr);
            for (auto& [id, ent] : caller.GetStage()->GetEntities()) {
                if (ent->GetName() == name) return LuaEntity(id, caller.GetStage());
            }
            return LuaEntity(INVALID_ENTITY_ID, nullptr);
        },
        "GetTransform", [](LuaEntity& e) -> TransformModule* {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            return ent ? ent->GetModule<TransformModule>() : nullptr;
        },
        "GetRigidbody", [](LuaEntity& e) -> RigidBodyModule* {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            return ent ? ent->GetModule<RigidBodyModule>() : nullptr;
        },
        "GetBoxCollider", [](LuaEntity& e) -> BoxColliderModule* {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            return ent ? ent->GetModule<BoxColliderModule>() : nullptr;
        },
        "GetSphereCollider", [](LuaEntity& e) -> SphereColliderModule* {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            return ent ? ent->GetModule<SphereColliderModule>() : nullptr;
        },
        "GetCapsuleCollider", [](LuaEntity& e) -> CapsuleColliderModule* {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            return ent ? ent->GetModule<CapsuleColliderModule>() : nullptr;
        },
        "GetLight", [](LuaEntity& e) -> LightModule* {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            return ent ? ent->GetModule<LightModule>() : nullptr;
        },
        "GetCamera", [](LuaEntity& e) -> CameraModule* {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            return ent ? ent->GetModule<CameraModule>() : nullptr;
        },
        "GetAudioSource", [](LuaEntity& e) -> AudioSourceModule* {
            Entity* ent = e.GetStage()->GetEntity(e.GetID());
            return ent ? ent->GetModule<AudioSourceModule>() : nullptr;
        },
        "GetTriggerEnters", [](LuaEntity& e) {
            std::vector<LuaEntity> entities;
            auto* rb = e.GetStage()->GetEntity(e.GetID())->GetModule<RigidBodyModule>();
            if (rb) {
                for (EntityID id : rb->triggerEnters) {
                    entities.push_back(LuaEntity(id, e.GetStage()));
                }
            }
            return entities; // Sol2 automatically converts std::vector to a Lua table array!
        },
        "GetTriggerExits", [](LuaEntity& e) {
            std::vector<LuaEntity> entities;
            auto* rb = e.GetStage()->GetEntity(e.GetID())->GetModule<RigidBodyModule>();
            if (rb) {
                for (EntityID id : rb->triggerExits) {
                    entities.push_back(LuaEntity(id, e.GetStage()));
                }
            }
            return entities;
        }
    );
}