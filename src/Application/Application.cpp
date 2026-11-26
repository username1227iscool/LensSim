#include "Application/Application.h"

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <implot.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>

#include "Core/Log/Log.h"
#include <stdexcept>

#include "Optics/OpticsCore.h"
#include "Optics/Lens/lensProp.h"
#include "Core/Math/Types.h"

#include "Rendering/ImageCore.h"

namespace ls {

Application::Application(int w, int h, const char* title) {
    glfwSetErrorCallback([](int code, const char* msg) { LS_ERROR("GLFW {}: {}", code, msg); });
    if (!glfwInit()) throw std::runtime_error("glfwInit failed");

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef LS_DEBUG
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
#endif

    m_window = glfwCreateWindow(w, h, title, nullptr, nullptr);
    if (!m_window) throw std::runtime_error("glfwCreateWindow failed (OpenGL 4.5 required)");
    glfwMakeContextCurrent(m_window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)))
        throw std::runtime_error("GLAD failed to load OpenGL");

    // Create test image
    Image testImage = CreateTestImage(1920, 1080);

    // Upload image to GPU
    imageTexture = CreateImageTexture(testImage);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(m_window, true);
    ImGui_ImplOpenGL3_Init("#version 450");

    LS_INFO("initilized");
    
    /*ray rIn = {0,10,-0.08976,1};
    LS_INFO("ray in:");
    rIn.printContent();
    lensE lens = {100,-100,1.5,100,0,0};

    ray out = ls::ApplyTransform(rIn,lens);
    LS_INFO("ray out:");
    out.printContent();*/

}

Application::~Application() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();
    if (m_window) glfwDestroyWindow(m_window);
    glfwTerminate();
}

int Application::Run() {
    while (!glfwWindowShouldClose(m_window)) {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();


        if (ui::DrawMainShell(m_panels)) glfwSetWindowShouldClose(m_window, GLFW_TRUE);
          

        ImGui::Render();
        int fbw, fbh;
        glfwGetFramebufferSize(m_window, &fbw, &fbh);
        glViewport(0, 0, fbw, fbh);
        glClearColor(0.08f, 0.08f, 0.09f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(m_window);
    }
    return 0;
}

}
