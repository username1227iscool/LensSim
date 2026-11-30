#include "UI/Panels/Panels.h"
#include <imgui.h>
#include <imgui_internal.h>

namespace ls::ui {

void DrawProperties(bool& open) {
    if (!open) return;
    if (ImGui::Begin(kProperties, &open)) {
        ImGui::TextDisabled("Reserved for future settings.");
    }
    ImGui::End();
}

void DrawImagePreview(bool& open) {
    if (!open) return;
    if (ImGui::Begin(kImagePreview, &open)) {
        ImGui::TextDisabled("Simulated photograph (Stage 7)");
    }
    ImGui::End();
}

static void BuildDefaultLayout(ImGuiID root) {
    ImGui::DockBuilderRemoveNode(root);
    ImGui::DockBuilderAddNode(root, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(root, ImGui::GetMainViewport()->WorkSize);

    ImGuiID center = root;
    ImGuiID left   = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left,  0.22f, nullptr, &center);
    ImGuiID right  = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.22f, nullptr, &center);
    ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down,  0.34f, nullptr, &center);

    ImGui::DockBuilderDockWindow(kLensEditor,   left);
    ImGui::DockBuilderDockWindow(kRayInput,     right);
    ImGui::DockBuilderDockWindow(kProperties,   right);
    ImGui::DockBuilderDockWindow(kRayViewport,  center);
    ImGui::DockBuilderDockWindow(kAnalysis,     bottom);
    ImGui::DockBuilderDockWindow(kImagePreview, bottom);
    ImGui::DockBuilderFinish(root);
}

bool DrawMainShell(PanelState& p) {
    bool exitRequested = false;

    // Refresh the analysis for the current lens. Cheap (a few hundred rays), so no caching needed.
    p.analysisResult = AnalyzeCollimatedBeam(p.design, p.analysisSettings);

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
            if (ImGui::MenuItem("New", "Ctrl+N")) p.fileRequest = FileAction::New;
            if (ImGui::MenuItem("Open...", "Ctrl+O")) p.fileRequest = FileAction::Open;
            if (ImGui::BeginMenu("Open preset")) {
                const auto presets = ListLensFiles(PresetDirectory());
                if (presets.empty()) ImGui::TextDisabled("No presets found in assets/presets");
                for (const auto& f : presets)
                    if (ImGui::MenuItem(f.stem().string().c_str())) {
                        p.requestedPath = f;
                        p.fileRequest = FileAction::OpenPath;
                    }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Import prescription")) {
                const auto tables = ListFiles(PrescriptionDirectory(), ".csv");
                if (tables.empty()) ImGui::TextDisabled("No tables found in assets/prescriptions");
                for (const auto& f : tables)
                    if (ImGui::MenuItem(f.stem().string().c_str())) {
                        p.requestedPath = f;
                        p.fileRequest = FileAction::OpenPath;
                    }
                ImGui::EndMenu();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Save", "Ctrl+S")) p.fileRequest = FileAction::Save;
            if (ImGui::MenuItem("Save As...", "Ctrl+Shift+S")) p.fileRequest = FileAction::SaveAs;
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
            ImGui::MenuItem(kLensEditor,   nullptr, &p.lensEditor);
            ImGui::MenuItem(kProperties,   nullptr, &p.properties);
            ImGui::MenuItem(kRayViewport,  nullptr, &p.rayViewport);
            ImGui::MenuItem(kRayInput,     nullptr, &p.rayInput);
            ImGui::MenuItem(kImagePreview, nullptr, &p.imagePreview);
            ImGui::MenuItem(kAnalysis,     nullptr, &p.analysis);
            ImGui::Separator();
            ImGui::MenuItem("ImGui Demo",  nullptr, &p.imguiDemo);
            ImGui::EndMenu();
        }

        // Right-aligned: current file (* = unsaved changes) and the latest status message.
        std::string right = DisplayName(p) + (p.dirty ? "*" : "");
        if (!p.status.empty() && ImGui::GetTime() < p.statusUntil) right = p.status + "    |    " + right;
        const float w = ImGui::CalcTextSize(right.c_str()).x + 16.0f;
        ImGui::SameLine(ImGui::GetWindowWidth() - w);
        ImGui::TextDisabled("%s", right.c_str());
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
    DrawAnalysis(p);
    if (p.imguiDemo) ImGui::ShowDemoWindow(&p.imguiDemo);

    DrawFileDialogs(p);          // shortcuts + modal dialogs
    return exitRequested;
}

}
