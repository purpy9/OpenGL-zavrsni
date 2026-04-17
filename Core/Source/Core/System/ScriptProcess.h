#ifndef SCRIPTPROCESS_H
#define SCRIPTPROCESS_H

#include "../ECS/Stage.h"
#include <sol/sol.hpp>

class ScriptProcess {
public:
    ScriptProcess();
    ~ScriptProcess() = default;

    void OnRuntimeStart(Stage& stage);
    void OnRuntimeStop();
    void Update(Stage& stage, float deltaTime);

private:
    sol::state m_Lua;
};

#endif // !SCRIPTPROCESS_H