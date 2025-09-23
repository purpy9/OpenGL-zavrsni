project "Editor"
   kind "ConsoleApp"
   language "C++"
   cppdialect "C++20"
   targetdir "Binaries/%{cfg.buildcfg}"
   staticruntime "off"

   files { "Source/**.h", "Source/**.cpp", "Source/**.hpp", "Source/**.c", "../External/glad/src/glad.c" }

   includedirs
   {
      "Source",
      "../Core/Source",
      "../External/cgltf",
      "../External/glad/include",
      "../External/glfw/include",
      "../External/glm"
   }

   libdirs
   {
      "../External/glfw/lib-vc2022"
   }

   links
   {
      "Core",
   
      "glfw3_mt",
      "opengl32" -- example, depending on platform
   }

   targetdir ("../Binaries/" .. OutputDir .. "/%{prj.name}")
   objdir ("../Binaries/Intermediates/" .. OutputDir .. "/%{prj.name}")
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
    '{COPYDIR} "%OpenGL-zavrsni/Resources" "%Binaries/windows-x86_64/Debug/Editor/Resources"'
}