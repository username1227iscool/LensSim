#include "UI/Panels/Panels.h"
#include <imgui.h>
#include <imgui_internal.h>
#include <implot.h>
#include "Rendering/ImageCore.h"

namespace ls::ui {

    void DrawProperties(bool& open) {
        if (!open) return;
        if (ImGui::Begin(kProperties, &open)) {
            ImGui::TextDisabled("No element selected");
            ImGui::Separator();
            ImGui::TextWrapped("Front radius, rear radius, thickness, diameter, glass, coating...");
        }
        ImGui::End();
    }

    void DrawImagePreview(bool& open) {
        if (!open) return;

        ImGui::Begin("Image Preview");

        static bool showImage = false;

        if (ImGui::Button("Draw Image")) {
            showImage = true;
        }

        ImGui::SameLine();

        if (ImGui::Button("Clear")) {
            showImage = false;
        }

        ImGui::Separator();

        if (showImage && imageTexture != 0) {
            ImGui::Image(
                (ImTextureID)(intptr_t)imageTexture,
                ImVec2(800, 450)
            );
        }

        ImGui::End();
    }

    void DrawAnalysis(bool& open) {
        if (!open) return;
        if (ImGui::Begin(kAnalysis, &open)) {
            if (ImPlot::BeginPlot("MTF (placeholder)", ImVec2(-1, -1))) {
                ImPlot::SetupAxes("Spatial frequency (lp/mm)", "Contrast");
                ImPlot::SetupAxesLimits(0, 100, 0, 1);
                static const double x[] = { 0, 20, 40, 60, 80, 100 };
                static const double y[] = { 1, 0.9, 0.7, 0.45, 0.25, 0.1 };
                ImPlot::PlotLine("on-axis", x, y, 6);
                ImPlot::EndPlot();
            }
        }
        ImGui::End();
    }

    static void BuildDefaultLayout(ImGuiID root) {
        ImGui::DockBuilderRemoveNode(root);
        ImGui::DockBuilderAddNode(root, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(root, ImGui::GetMainViewport()->WorkSize);

        ImGuiID center = root;
        ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.18f, nullptr, &center);
        ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.24f, nullptr, &center);
        ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.30f, nullptr, &center);

        ImGui::DockBuilderDockWindow(kLensEditor, left);
        ImGui::DockBuilderDockWindow(kProperties, right);
        ImGui::DockBuilderDockWindow(kRayInput, right);
        ImGui::DockBuilderDockWindow(kRayViewport, center);
        ImGui::DockBuilderDockWindow(kImagePreview, bottom);
        ImGui::DockBuilderDockWindow(kAnalysis, bottom);
        ImGui::DockBuilderFinish(root);
    }

    bool DrawMainShell(PanelState& p) {
        bool exitRequested = false;

        ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::SetNextWindowViewport(vp->ID);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        const ImGuiWindowFlags host =
            ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;
        ImGui::Begin("##DockHost", nullptr, host);
        ImGui::PopStyleVar(3);

        if (ImGui::BeginMenuBar()) {
            if (ImGui::BeginMenu("File")) {
                ImGui::MenuItem("New Lens", "Ctrl+N", false, false);
                ImGui::MenuItem("Open...", "Ctrl+O", false, false);
                ImGui::MenuItem("Save", "Ctrl+S", false, false);
                ImGui::Separator();
                if (ImGui::MenuItem("Exit", "Alt+F4")) exitRequested = true;
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Edit")) {
                ImGui::MenuItem("Undo", "Ctrl+Z", false, false);
                ImGui::MenuItem("Redo", "Ctrl+Y", false, false);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("View")) {
                ImGui::MenuItem(kLensEditor, nullptr, &p.lensEditor);
                ImGui::MenuItem(kProperties, nullptr, &p.properties);
                ImGui::MenuItem(kRayViewport, nullptr, &p.rayViewport);
                ImGui::MenuItem(kRayInput, nullptr, &p.rayInput);
                ImGui::MenuItem(kImagePreview, nullptr, &p.imagePreview);
                ImGui::MenuItem(kAnalysis, nullptr, &p.analysis);
                ImGui::Separator();
                ImGui::MenuItem("ImGui Demo", nullptr, &p.imguiDemo);
                ImGui::EndMenu();
            }
            ImGui::EndMenuBar();
        }

        const ImGuiID dock = ImGui::GetID("MainDockSpace");
        if (ImGui::DockBuilderGetNode(dock) == nullptr) BuildDefaultLayout(dock);
        ImGui::DockSpace(dock, ImVec2(0, 0), ImGuiDockNodeFlags_PassthruCentralNode);
        ImGui::End();

        DrawLensEditor(p);
        DrawProperties(p.properties);
        DrawRayViewport(p);
        DrawRayInput(p);
        DrawImagePreview(p.imagePreview);
        DrawAnalysis(p.analysis);
        if (p.imguiDemo) ImGui::ShowDemoWindow(&p.imguiDemo);

        return exitRequested;
    }

}