
-- LensSimulator workspace
-- Usage: scripts\Generate.bat   (or: premake5 vs2022)

newoption { trigger = "opencv", description = "Enable OpenCV (reads OPENCV_DIR env var)" }
newoption { trigger = "opencv-version", value = "4100", default = "4100",
            description = "OpenCV lib suffix, e.g. 4100 -> opencv_world4100(d).lib" }

newoption { trigger = "avx2", description = "Compile with AVX2 (faster ray tracing / FFT; needs a 2013+ CPU)" }

workspace "LensSimulator"
    architecture "x86_64"
    configurations { "Debug", "Release", "Dist" }
    startproject "LensApp"
    flags { "MultiProcessorCompile" }

    language "C++"
    cppdialect "C++20"
    cdialect "C11"
    staticruntime "off"
    systemversion "latest"
    warnings "Extra"
    defines { "_CRT_SECURE_NO_WARNINGS", "NOMINMAX" }

    externalwarnings "Off"

    filter "toolset:msc*"
        buildoptions { "/utf-8", "/Zc:__cplusplus" }
        conformancemode "On"
    filter {}

    if _OPTIONS["avx2"] then
        vectorextensions "AVX2"
    end

    filter "configurations:Debug"
        defines { "LS_DEBUG" }
        runtime "Debug"
        symbols "On"
    filter "configurations:Release"
        defines { "LS_RELEASE", "NDEBUG" }
        runtime "Release"
        optimize "Speed"
        symbols "On"
    filter "configurations:Dist"
        defines { "LS_DIST", "NDEBUG" }
        runtime "Release"
        optimize "Speed"
        symbols "Off"
    filter {}

outputdir = "%{cfg.buildcfg}-%{cfg.system}-%{cfg.architecture}"

-- Paths --------------------------------------------------------------------
VENDOR = "%{wks.location}/vendor"

Inc = {
    src    = "%{wks.location}/src",
    glfw   = VENDOR .. "/glfw/include",
    glad   = VENDOR .. "/glad/include",
    imgui  = VENDOR .. "/imgui",
    implot = VENDOR .. "/implot",
    eigen  = VENDOR .. "/eigen",
    stb    = VENDOR .. "/stb",
    glm    = VENDOR .. "/glm",
    spdlog = VENDOR .. "/spdlog/include",
    json   = VENDOR .. "/json",
    fft    = VENDOR .. "/pocketfft",
}

-- Global include directories -----------------------------------------------
-- Every project can now include these vendor headers.
includedirs {
    Inc.src
}

externalincludedirs {
    Inc.glfw,
    Inc.glad,
    Inc.imgui,
    Inc.implot,
    Inc.eigen,
    Inc.stb,
    Inc.glm,
    Inc.spdlog,
    Inc.json,
    Inc.fft
}

-- Header-only libraries every engine project may use.
local function useCommonLibs()
    defines { "SPDLOG_HEADER_ONLY" }
end

local function useOpenCV()
    if not _OPTIONS["opencv"] then return end

    local dir = os.getenv("OPENCV_DIR")
    if not dir then
        error("--opencv given but OPENCV_DIR is not set (e.g. C:/opencv/build)")
    end

    defines { "LS_USE_OPENCV" }
    externalincludedirs { dir .. "/include" }
    libdirs { dir .. "/x64/vc16/lib" }

    local v = _OPTIONS["opencv-version"]

    filter "configurations:Debug"
        links { "opencv_world" .. v .. "d" }
    filter "configurations:not Debug"
        links { "opencv_world" .. v }
    filter {}
end

-- Third-party libraries ------------------------------------------------------
group "Dependencies"
    include "premake/glfw.lua"
    include "premake/glad.lua"
    include "premake/imgui.lua"
    include "premake/implot.lua"
group ""

-- LensCore: Core + Optics + Simulation -------------------------------------
project "LensCore"
    kind "StaticLib"
    targetdir ("%{wks.location}/bin/" .. outputdir .. "/%{prj.name}")
    objdir    ("%{wks.location}/bin-int/" .. outputdir .. "/%{prj.name}")

    files {
        "src/Core/**.h", "src/Core/**.cpp",
        "src/Optics/**.h", "src/Optics/**.cpp",
        "src/Simulation/**.h", "src/Simulation/**.cpp",
        "src/Core/**.md", "src/Optics/**.md", "src/Simulation/**.md",
    }

    useCommonLibs()
    useOpenCV()

    filter "toolset:msc*"
        buildoptions { "/openmp" }
    filter {}

-- LensRender: OpenGL rendering ----------------------------------------------
project "LensRender"
    kind "StaticLib"
    targetdir ("%{wks.location}/bin/" .. outputdir .. "/%{prj.name}")
    objdir    ("%{wks.location}/bin-int/" .. outputdir .. "/%{prj.name}")

    files {
        "src/Rendering/**.h",
        "src/Rendering/**.cpp",
        "src/Rendering/**.md"
    }

    useCommonLibs()
    links { "LensCore", "Glad" }

-- LensUI: Dear ImGui panels --------------------------------------------------
project "LensUI"
    kind "StaticLib"
    targetdir ("%{wks.location}/bin/" .. outputdir .. "/%{prj.name}")
    objdir    ("%{wks.location}/bin-int/" .. outputdir .. "/%{prj.name}")

    files {
        "src/UI/**.h",
        "src/UI/**.cpp",
        "src/UI/**.md"
    }

    useCommonLibs()
    links { "LensCore", "LensRender", "ImGui", "ImPlot" }

-- LensApp: Windows executable -----------------------------------------------
project "LensApp"
    kind "WindowedApp"
    targetname "LensSimulator"
    targetdir ("%{wks.location}/bin/" .. outputdir .. "/%{prj.name}")
    objdir    ("%{wks.location}/bin-int/" .. outputdir .. "/%{prj.name}")
    debugdir  "%{wks.location}"
    entrypoint "mainCRTStartup"

    files {
        "src/Application/**.h",
        "src/Application/**.cpp"
    }

    useCommonLibs()
    defines { "GLFW_INCLUDE_NONE" }

    links {
        "LensUI",
        "LensRender",
        "LensCore",
        "ImPlot",
        "ImGui",
        "Glad",
        "GLFW",
        "opengl32"
    }

    links {
        "user32",
        "gdi32",
        "shell32",
        "advapi32",
        "comdlg32",
        "ole32",
        "dwmapi"
    }

    useOpenCV()

    postbuildcommands {
        '{COPYDIR} "%{wks.location}/assets" "%{cfg.targetdir}/assets"'
    }

    filter "configurations:Debug"
        kind "ConsoleApp"
    filter "configurations:Dist"
        kind "WindowedApp"
    filter {}

-- LensTests: optical engine tests -------------------------------------------
project "LensTests"
    kind "ConsoleApp"
    targetdir ("%{wks.location}/bin/" .. outputdir .. "/%{prj.name}")
    objdir    ("%{wks.location}/bin-int/" .. outputdir .. "/%{prj.name}")

    files {
        "tests/**.h",
        "tests/**.cpp"
    }

    useCommonLibs()
    links { "LensCore" }
    useOpenCV()

-- Non-code files -------------------------------------------------------------
group "Misc"
project "SolutionFiles"
    kind "None"

    files {
        "premake5.lua",
        "premake/**.lua",
        "scripts/**.bat",
        "installer/**.iss",
        "README.md",
        ".gitignore",
        "assets/**"
    }
group ""
