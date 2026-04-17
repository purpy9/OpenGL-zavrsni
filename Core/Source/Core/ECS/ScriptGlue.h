#ifndef SCRIPTGLUE_H
#define SCRIPTGLUE_H

#include <sol/sol.hpp>
#include "LuaEntity.h"
#include <glm.hpp>

class ScriptGlue {
public:
    // Called once when the engine starts to bind everything to Lua
    static void Register(sol::state& lua);

private:
    // --- Internal Safe API ---
    static void Transform_SetPosition(LuaEntity& entity, float x, float y, float z);
    static glm::vec3 Transform_GetPosition(LuaEntity& entity);
    static void Transform_SetRotation(LuaEntity& entity, float x, float y, float z);
};

#endif // !SCRIPTGLUE_H