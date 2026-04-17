#ifndef SCRIPTMODULE_H
#define SCRIPTMODULE_H

#include <string>
#include <sol/sol.hpp>

struct ScriptModule : public Module {
    std::string scriptPath = "";

    // The isolated environment specifically for this entity instance
    sol::environment env;

    // Cached Unity-style functions
    sol::function onStart;
    sol::function onUpdate;

    bool hasStarted = false;
};

#endif