// Where the user sets up the light: global beam settings, then one entry per source.
// The viewport reads PanelState and traces the rays; this panel only edits numbers.
#include "UI/Panels/Panels.h"
#include <imgui.h>
#include <cstdio>

namespace ls::ui {

void DrawRayInput(PanelState& s) {
    if (!s.rayInput) return;
    if (ImGui::Begin(kRayInput, &s.rayInput)) {
        // ---- Beam settings (shared by all sources) ---------------------------------------
        ImGui::SeparatorText("Beam");
        int mode = static_cast<int>(s.beamMode);
        const char* modes[] = {"Collimated beam (object at infinity)", "Point source (fan of rays)"};
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        if (ImGui::Combo("##mode", &mode, modes, 2)) s.beamMode = static_cast<BeamMode>(mode);

        int total = s.raysPerSource;
        if (ImGui::SliderInt("Rays per source", &total, 1, 61)) s.raysPerSource = total | 1;   // keep it odd
        ImGui::SliderFloat("Beam fill", &s.beamFill, 0.1f, 1.0f, "%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Fraction of the first lens's semi-diameter the rays cover.");
        ImGui::Checkbox("Show paraxial (small-angle) rays", &s.showParaxial);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Faint lines: the approximation the old matrix maths gives.\nThe gap between them and the solid rays IS the aberration.");
        ImGui::Checkbox("Show focus markers", &s.showFocusMarkers);

        // ---- Sources -----------------------------------------------------------------------
        ImGui::SeparatorText("Sources");
        if (ImGui::Button("Add source")) {
            DisplayRay r;
            r.color[0] = 0.5f; r.color[1] = 1.0f; r.color[2] = 0.4f;
            s.rays.push_back(r);
            s.selectedRay = static_cast<int>(s.rays.size()) - 1;
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(s.selectedRay < 0 || s.selectedRay >= static_cast<int>(s.rays.size()));
        const bool del = ImGui::Button("Delete");
        ImGui::EndDisabled();

        for (int i = 0; i < static_cast<int>(s.rays.size()); ++i) {
            ImGui::PushID(i);
            ImGui::Checkbox("##vis", &s.rays[i].visible);
            ImGui::SameLine();
            ImGui::ColorButton("##col", ImVec4(s.rays[i].color[0], s.rays[i].color[1], s.rays[i].color[2], 1.0f),
                               ImGuiColorEditFlags_NoTooltip, ImVec2(14, 14));
            ImGui::SameLine();
            char label[32];
            std::snprintf(label, sizeof label, "Source %d", i + 1);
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
            ImGui::SliderFloat("Angle (rad)", &r.angleRad, -1.2f, 1.2f, "%.3f");
            ImGui::ColorEdit3("Colour", r.color, ImGuiColorEditFlags_NoInputs);
            ImGui::TextDisabled("Angle %.1f deg   (0 = along the optical axis, + = up)", r.angleRad * 57.29578f);
        } else {
            ImGui::TextDisabled("No source selected");
        }
    }
    ImGui::End();
}

}
