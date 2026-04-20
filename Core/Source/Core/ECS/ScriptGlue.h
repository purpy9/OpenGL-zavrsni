#ifndef SCRIPTGLUE_H
#define SCRIPTGLUE_H

#include <sol/sol.hpp>
#include "LuaEntity.h"

class ScriptGlue {
public:
    static void Register(sol::state& lua);
    static void SetGameFocused(bool focused);

private:
    static bool s_IsGameFocused;
};

#endif // !SCRIPTGLUE_H