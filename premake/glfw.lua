project "GLFW"
    kind "StaticLib"
    language "C"
    targetdir ("%{wks.location}/bin/" .. outputdir .. "/%{prj.name}")
    objdir    ("%{wks.location}/bin-int/" .. outputdir .. "/%{prj.name}")
    warnings "Off"

    local g = VENDOR .. "/glfw"
    files {
        g .. "/include/GLFW/glfw3.h", g .. "/include/GLFW/glfw3native.h",
        g .. "/src/context.c", g .. "/src/init.c", g .. "/src/input.c",
        g .. "/src/monitor.c", g .. "/src/platform.c", g .. "/src/vulkan.c",
        g .. "/src/window.c", g .. "/src/egl_context.c", g .. "/src/osmesa_context.c",
        g .. "/src/null_init.c", g .. "/src/null_joystick.c",
        g .. "/src/null_monitor.c", g .. "/src/null_window.c",
        g .. "/src/win32_init.c", g .. "/src/win32_joystick.c", g .. "/src/win32_module.c",
        g .. "/src/win32_monitor.c", g .. "/src/win32_thread.c", g .. "/src/win32_time.c",
        g .. "/src/win32_window.c", g .. "/src/wgl_context.c",
    }
    externalincludedirs { g .. "/include" }
    defines { "_GLFW_WIN32" }
