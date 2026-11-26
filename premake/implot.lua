project "ImPlot"
    kind "StaticLib"
    language "C++"
    targetdir ("%{wks.location}/bin/" .. outputdir .. "/%{prj.name}")
    objdir    ("%{wks.location}/bin-int/" .. outputdir .. "/%{prj.name}")
    warnings "Off"

    local p = VENDOR .. "/implot"
    files { p .. "/implot.cpp", p .. "/implot_items.cpp", p .. "/implot_demo.cpp" }
    externalincludedirs { p, VENDOR .. "/imgui" }
