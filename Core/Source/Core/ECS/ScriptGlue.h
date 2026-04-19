#ifndef SCRIPTGLUE_H
#define SCRIPTGLUE_H

#include <sol/sol.hpp>
#include "LuaEntity.h"

class ScriptGlue {
public:
    static void Register(sol::state& lua);
};

#endif // !SCRIPTGLUE_H