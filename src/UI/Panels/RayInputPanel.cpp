// Where the user types a ray. The viewport just reads PanelState::rays and draws them.
#include "UI/Panels/Panels.h"
#include <imgui.h>
#include <cstdio>

namespace ls::ui {

    void DrawRayInput(PanelState& s) {
        if (!s.rayInput) return;
        if (ImGui::Begin(kRayInput, &s.rayInput)) {
            if (ImGui::Button("Add ray")) {
                DisplayRay r;
                r.start[1] = 0.0f; r.angleRad = 0.1f;             // something visible near the axis
                s.rays.push_back(r);
                s.selectedRay = static_cast<int>(s.rays.size()) - 1;
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(s.selectedRay < 0 || s.selectedRay >= static_cast<int>(s.rays.size()));
            const bool del = ImGui::Button("Delete");
            ImGui::EndDisabled();

            ImGui::Separator();
            for (int i = 0; i < static_cast<int>(s.rays.size()); ++i) {
                ImGui::PushID(i);
                ImGui::Checkbox("##vis", &s.rays[i].visible);
                ImGui::SameLine();
                ImGui::ColorButton("##col", ImVec4(s.rays[i].color[0], s.rays[i].color[1], s.rays[i].color[2], 1.0f),
                    ImGuiColorEditFlags_NoTooltip, ImVec2(14, 14));
                ImGui::SameLine();
                char label[32];
                std::snprintf(label, sizeof label, "Ray %d", i + 1);
                if (ImGui::Selectable(label, i == s.selectedRay)) s.selectedRay = i;
                ImGui::PopID();
            }

            if (del) {                                            // erase after the loop, never during it
                s.rays.erase(s.rays.begin() + s.selectedRay);
                s.selectedRay = s.rays.empty() ? -1 : (s.selectedRay > 0 ? s.selectedRay - 1 : 0);
            }

            ImGui::Separator();
            if (s.selectedRay >= 0 && s.selectedRay < static_cast<int>(s.rays.size())) {
                DisplayRay& r = s.rays[s.selectedRay];
                ImGui::DragFloat2("Start (z, y) mm", r.start, 0.1f, 0.0f, 0.0f, "%.2f");
                ImGui::SliderFloat("Angle (rad)", &r.angleRad, -3.14159265f, 3.14159265f, "%.3f");
                ImGui::ColorEdit3("Colour", r.color, ImGuiColorEditFlags_NoInputs);
                ImGui::TextDisabled("Angle %.1f deg   (0 = along the optical axis, + = up)", r.angleRad * 57.29578f);
            }
            else {
                ImGui::TextDisabled("No ray selected");
            }
        }
        ImGui::End();
    }

}
