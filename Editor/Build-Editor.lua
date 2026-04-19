---@diagnostic disable: undefined-global
project "Editor"
   kind "ConsoleApp"
   language "C++"
   toolset "v145"
   cppdialect "C++latest"
   targetdir "binaries/%{cfg.buildcfg}"
   staticruntime "On"
   rtti "On"

   defines {
       "JPH_PROFILE_ENABLED",
       "JPH_DEBUG_RENDERER",
       "JPH_OBJECT_STREAM",
       "JPH_FLOATING_POINT_EXCEPTIONS_ENABLED",
       "_CRT_SECURE_NO_WARNINGS"
    }

   files {
    "source/**.h",
    "source/**.cpp",
    "source/**.hpp",
    "source/**.c",
    "../external/glad/src/glad.c",
	"../external/tinyfiledialogs/tinyfiledialogs.c",
	"../external/ufbx/ufbx.c",

    -- ImGui core
    "../external/imgui/imgui.cpp",
    "../external/imgui/imgui_draw.cpp",
    "../external/imgui/imgui_tables.cpp",
    "../external/imgui/imgui_widgets.cpp",
    "../external/imgui/imgui_demo.cpp",   -- optional (for demo window)
	
	"../external/imguizmo/ImGuizmo.cpp",

    -- ImGui backends
    "../external/imgui/imgui_impl_glfw.cpp",
    "../external/imgui/imgui_impl_opengl3.cpp"
	}

   includedirs
   {
      "source",
      "../core/Source",
      "../external/cgltf",
      "../external/glad/include",
      "../external/glfw/include",
      "../external/glm",
	  "../external/imgui",
	  "../external/imguizmo",
	  "../external/stb_image",
	  "../external/tinyfiledialogs",
	  "../external/tinyobjloader",
	  "../external/ufbx",
	  "../external/miniaudio",
	  "../external/JoltPhysics",
	  "../external/glaze/include",
      "../external/lua/include",
      "../external/sol/include"
   }

   libdirs
   {
      "../external/glfw/lib-vc2026",
      "../external/lua/lib"
   }
   links
   {
      "Core",
      "glfw3_mt",
      "opengl32",
      "lua54_mt.lib"
   }

   targetdir ("../binaries/" .. OutputDir .. "/%{prj.name}")
   objdir ("../binaries/intermediates/" .. OutputDir .. "/%{prj.name}")
   debugdir "%{wks.location}"

   filter "system:windows"
       systemversion "latest"
       defines { "WINDOWS" }

   filter "configurations:Debug"
       defines { "DEBUG" }
       runtime "Debug"
       symbols "On"

   filter "configurations:Release"
       defines { "RELEASE" }
       runtime "Release"
       optimize "On"
       symbols "On"

   filter "configurations:Dist"
       defines { "DIST" }
       runtime "Release"
       optimize "On"
       symbols "Off"
	   
	   
   postbuildcommands {
    -- Copy Resources to the build output (Debug/Release/Dist)
    '{COPYDIR} \\"%{wks.location}/resources\\" \\"%{cfg.targetdir}/resources\\"'
}