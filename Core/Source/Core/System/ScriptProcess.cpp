#include "ScriptProcess.h"
#include "../ECS/ScriptModule.h"
#include "../ECS/ScriptGlue.h"
#include "../ECS/LuaEntity.h"
#include "../Engine/Logger.h"

ScriptProcess::ScriptProcess() {
    // Initialize the Lua Virtual Machine and load standard libraries (math, string, etc.)
    m_Lua.open_libraries(sol::lib::base, sol::lib::math, sol::lib::string);

    // Register our C++ backend
    ScriptGlue::Register(m_Lua);
}

void ScriptProcess::OnRuntimeStart(Stage& stage) {
    for (auto& [id, entity] : stage.GetEntities()) {
        if (auto* script = entity->GetModule<ScriptModule>()) {
            if (script->scriptPath.empty()) continue;

            // 1. Create the isolated sandbox
            script->env = sol::environment(m_Lua, sol::create, m_Lua.globals());

            // 2. Safely compile/load the script
            auto result = m_Lua.safe_script_file(script->scriptPath, script->env);
            if (!result.valid()) {
                sol::error err = result;
                MANGO_CORE_ERROR << "Lua Syntax Error in " << script->scriptPath << ": " << err.what();
                continue;
            }

            // 3. Cache the functions
            sol::optional<sol::function> startFunc = script->env["OnStart"];
            if (startFunc) script->onStart = startFunc.value();

            sol::optional<sol::function> updateFunc = script->env["OnUpdate"];
            if (updateFunc) script->onUpdate = updateFunc.value();

            // 4. Execute OnStart immediately
            if (script->onStart) {
                LuaEntity wrapper(id, &stage);
                auto startResult = script->onStart(wrapper);
                if (!startResult.valid()) {
                    sol::error err = startResult;
                    MANGO_CORE_ERROR << "Lua Runtime Error (OnStart): " << err.what();
                    script->hasStarted = false; // Don't run OnUpdate for broken scripts
                    continue;
                }
            }

            script->hasStarted = true;
        }
    }
}

void ScriptProcess::OnRuntimeStop() {
    // Nothing strictly needed here for Lua, but you could clear out 
    // the environments or reset states if necessary.
}

void ScriptProcess::Update(Stage& stage, float deltaTime) {
    for (auto& [id, entity] : stage.GetEntities()) {
        if (auto* script = entity->GetModule<ScriptModule>()) {

            // Execute OnUpdate every frame
            if (script->hasStarted && script->onUpdate) {
                LuaEntity wrapper(id, &stage);

                auto updateResult = script->onUpdate(deltaTime, wrapper);
                if (!updateResult.valid()) {
                    sol::error err = updateResult;
                    MANGO_CORE_ERROR << "Lua Runtime Error (OnUpdate): " << err.what();
                }
            }
        }
    }
}