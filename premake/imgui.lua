-- Requires the *docking* branch of Dear ImGui in vendor/imgui
project "ImGui"
    kind "StaticLib"
    language "C++"
    targetdir ("%{wks.location}/bin/" .. outputdir .. "/%{prj.name}")
    objdir    ("%{wks.location}/bin-int/" .. outputdir .. "/%{prj.name}")
    warnings "Off"

    local i = VENDOR .. "/imgui"
    files {
        i .. "/imgui.cpp", i .. "/imgui_draw.cpp", i .. "/imgui_tables.cpp",
        i .. "/imgui_widgets.cpp", i .. "/imgui_demo.cpp",
        i .. "/backends/imgui_impl_glfw.cpp", i .. "/backends/imgui_impl_opengl3.cpp",
    }
    externalincludedirs { i, VENDOR .. "/glfw/include" }
