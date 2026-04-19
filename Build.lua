---@diagnostic disable: undefined-global
workspace "OpenGL-zavrsni"
    architecture "x64"
    startproject "Editor"
   
    configurations { "Debug", "Release", "Dist" }

    -- BUMPED TO C++ LATEST (C++23) FOR GLAZE
    cppdialect "C++latest" 

    -- Workspace-wide build options for MSVC
    filter "action:vs*"
        buildoptions { 
            "/permissive-",     -- Enable strict C++ conformance mode
            "/Zc:preprocessor"  -- Enable the modern standard preprocessor
        }
        
    filter ""

OutputDir = "%{cfg.system}-%{cfg.architecture}/%{cfg.buildcfg}"

group "core"
    include "core/build-core.lua"
group ""

include "editor/build-editor.lua"