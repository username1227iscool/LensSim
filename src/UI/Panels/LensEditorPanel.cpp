// Lens Editor: add, duplicate, delete and edit the glass elements of PanelState::design.
// Every edit marks the document as changed (dirty) so you get asked before losing it.
#include "UI/Panels/Panels.h"
#include "Core/Log/Log.h"
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace ls::ui {
namespace {

struct GlassPreset { const char* name; double n; };
// Approximate indices at 587.6 nm (d-line).
constexpr GlassPreset kGlass[] = {
    {"Fused silica", 1.4585}, {"PMMA (acrylic)", 1.4918}, {"N-BK7", 1.5168},
    {"Polycarbonate", 1.5855}, {"F2 flint", 1.6200}, {"Sapphire", 1.7682}, {"N-SF11 dense flint", 1.7847},
};

bool DragMm(const char* label, double& v, float speed, double lo, double hi, const char* fmt = "%.2f") {
    return ImGui::DragScalar(label, ImGuiDataType_Double, &v, speed, &lo, &hi, fmt);
}

// Radius editor: a Flat checkbox, the value, and a button to flip convex <-> concave.
bool RadiusField(const char* id, const char* label, double& R, double radiusWhenUnflattened) {
    bool changed = false;
    ImGui::PushID(id);
    bool flat = IsFlatRadius(R);
    if (ImGui::Checkbox("Flat", &flat)) {
        R = flat ? kFlatRadius : radiusWhenUnflattened;
        changed = true;
    }
    ImGui::SameLine();
    if (flat) {
        ImGui::TextDisabled("%s: flat", label);
    } else {
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 34.0f);
        if (DragMm(label, R, 0.5f, -5000.0, 5000.0, "%.2f mm")) {
            if (std::abs(R) < 1.0) R = R < 0 ? -1.0 : 1.0;              // radius 0 is not allowed
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("+/-")) { R = -R; changed = true; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Flip sign (convex <-> concave)");
    }
    ImGui::PopID();
    return changed;
}

void Touch(PanelState& s) { s.dirty = true; }

}

void DrawLensEditor(PanelState& s) {
    if (!s.lensEditor) return;
    if (ImGui::Begin(kLensEditor, &s.lensEditor)) {
        auto& els = s.design.elements;
        const int count = static_cast<int>(els.size());
        if (s.selectedLens >= count) s.selectedLens = count - 1;
        if (count > 0 && s.selectedLens < 0) s.selectedLens = 0;

        // ---- Add a lens from a shape + focal length ------------------------------------
        static int   shape = 0;
        static float focal = 100.0f;
        const char* shapes[] = {"Biconvex", "Plano-convex", "Biconcave", "Plano-concave"};
        ImGui::SeparatorText("Add lens");
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);
        ImGui::Combo("Shape", &shape, shapes, 4);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);
        ImGui::DragFloat("Focal length (mm)", &focal, 1.0f, 5.0f, 5000.0f, "%.1f");
        if (shape >= 2) ImGui::TextDisabled("Concave shapes give a negative focal length.");
        if (ImGui::Button("Add lens")) {
            Element e = MakeElement(static_cast<LensShape>(shape), focal);
            e.z = els.empty() ? 0.0 : els.back().z + 40.0;
            els.push_back(e);
            SortByPosition(s.design);
            s.selectedLens = static_cast<int>(els.size()) - 1;
            Touch(s);
            LS_INFO("Added {} f={} at z={}", e.name, focal, e.z);
        }

        // ---- The list --------------------------------------------------------------------
        ImGui::SeparatorText("Lenses (front to back)");
        if (els.empty()) ImGui::TextDisabled("No lenses yet. Add one above.");
        for (int i = 0; i < static_cast<int>(els.size()); ++i) {
            char label[128];
            std::snprintf(label, sizeof label, "%d. %s  -  %s   z = %.1f mm%s", i + 1, els[i].name.c_str(),
                          ShapeName(els[i]), els[i].z, els[i].cementToPrevious ? "   (cemented)" : "");
            if (ImGui::Selectable(label, i == s.selectedLens)) s.selectedLens = i;
        }

        const bool haveSelection = s.selectedLens >= 0 && s.selectedLens < static_cast<int>(els.size());
        ImGui::BeginDisabled(!haveSelection);
        if (ImGui::Button("Duplicate") && haveSelection) {
            Element copy = els[s.selectedLens];
            copy.cementToPrevious = false;
            copy.z += 40.0;
            copy.name += " copy";
            els.push_back(copy);
            SortByPosition(s.design);
            s.selectedLens = static_cast<int>(std::find_if(els.begin(), els.end(),
                                [&](const Element& e) { return e.name == copy.name && e.z == copy.z; }) - els.begin());
            Touch(s);
        }
        ImGui::SameLine();
        const bool del = ImGui::Button("Delete");
        ImGui::EndDisabled();
        if (del && haveSelection) {                                        // erase after the list, never inside it
            els.erase(els.begin() + s.selectedLens);
            SortByPosition(s.design);
            s.selectedLens = els.empty() ? -1 : std::min(s.selectedLens, static_cast<int>(els.size()) - 1);
            Touch(s);
        }

        // ---- Edit the selected lens ------------------------------------------------------
        if (s.selectedLens >= 0 && s.selectedLens < static_cast<int>(els.size())) {
            ImGui::SeparatorText("Selected lens");
            Element* e = &els[s.selectedLens];
            bool edited = false;

            char nameBuf[64];
            std::snprintf(nameBuf, sizeof nameBuf, "%s", e->name.c_str());
            if (ImGui::InputText("Name", nameBuf, sizeof nameBuf)) { e->name = nameBuf; edited = true; }

            if (s.selectedLens > 0) {
                bool glued = e->cementToPrevious;
                if (ImGui::Checkbox("Cemented to previous lens", &glued)) { e->cementToPrevious = glued; edited = true; }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Glue this lens to the one in front: they share one surface and touch.\n"
                                      "Used in achromatic doublets and most photographic lenses.");
            }
            const bool glued = e->cementToPrevious;
            ImGui::BeginDisabled(glued);                       // a cemented lens is positioned by the one in front
            if (DragMm("Position z (mm)", e->z, 0.2f, -10000.0, 10000.0)) {
                const std::string keepName = e->name;                      // re-sort, then find it again
                const double keepZ = e->z;
                SortByPosition(s.design);
                for (int i = 0; i < static_cast<int>(els.size()); ++i)
                    if (els[i].z == keepZ && els[i].name == keepName) { s.selectedLens = i; break; }
                e = &els[s.selectedLens];
                edited = true;
            }
            ImGui::EndDisabled();
            edited |= DragMm("Thickness (mm)", e->centerThickness, 0.1f, 0.1, 200.0);
            edited |= DragMm("Semi-diameter (mm)", e->semiDiameter, 0.2f, 0.5, 200.0);

            edited |= DragMm("Refractive index n", e->n, 0.001f, 1.0, 3.0, "%.4f");
            if (ImGui::BeginCombo("Glass preset", "Choose...")) {
                for (const GlassPreset& g : kGlass) {
                    char item[64];
                    std::snprintf(item, sizeof item, "%s  (n = %.4f)", g.name, g.n);
                    if (ImGui::Selectable(item)) { e->n = g.n; edited = true; }
                }
                ImGui::EndCombo();
            }

            if (glued) {
                ImGui::TextDisabled("Front surface: shared with the previous lens's rear surface (%.2f mm)", e->frontRadius);
            } else {
                edited |= RadiusField("front", "Front radius", e->frontRadius, 100.0);
            }
            edited |= RadiusField("rear",  "Rear radius",  e->rearRadius, -100.0);
            ImGui::TextDisabled("+ radius: centre of curvature on the right.  Biconvex = front +, rear -.");
            if (edited) {
                SortByPosition(s.design);                      // keeps cemented groups consistent
                Touch(s);
                e = &els[s.selectedLens];                      // the vector was rebuilt: look the element up again
            }

            // Read-outs
            ImGui::Separator();
            if (e->cementToPrevious || (s.selectedLens + 1 < static_cast<int>(els.size()) && els[s.selectedLens + 1].cementToPrevious)) {
                ImGui::TextDisabled("Part of a cemented group: see the Analysis panel for the focal length.");
            } else {
                const double f = ElementFocalLength(*e, s.design.surroundingIndex);
                if (std::isinf(f)) ImGui::Text("Focal length: infinite (no focusing power)");
                else ImGui::Text("Focal length: %.2f mm  %s", f, f > 0 ? "(converging)" : "(diverging)");
            }
            ImGui::Text("Edge thickness: %.2f mm", EdgeThickness(*e));
        }

        // ---- Aperture stop -----------------------------------------------------------------
        ImGui::SeparatorText("Aperture stop");
        {
            ApertureStop& stop = s.design.stop;
            bool on = stop.enabled;
            if (ImGui::Checkbox("Use an aperture stop", &on)) {
                stop.enabled = on;
                if (on) {                                         // start just in front of the first lens
                    stop.z = els.empty() ? 0.0 : els.front().z - 0.5 * els.front().centerThickness - 5.0;
                    stop.semiDiameter = els.empty() ? 10.0 : 0.6 * els.front().semiDiameter;
                }
                Touch(s);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("A ring that blocks outer rays. It sets the f-number and cuts aberration.\n"
                                  "It must sit in an air gap (not inside glass).");
            if (stop.enabled) {
                bool changed = DragMm("Stop position z (mm)", stop.z, 0.2f, -10000.0, 10000.0);
                changed |= DragMm("Stop semi-diameter (mm)", stop.semiDiameter, 0.1f, 0.2, 200.0);
                if (changed) Touch(s);
            }
        }

        // ---- Problems --------------------------------------------------------------------
        const std::vector<Issue> issues = Validate(s.design);
        if (!issues.empty()) {
            ImGui::SeparatorText("Problems");
            for (const Issue& i : issues) {
                ImGui::PushStyleColor(ImGuiCol_Text, i.error ? ImVec4(1.0f, 0.4f, 0.35f, 1.0f) : ImVec4(1.0f, 0.8f, 0.3f, 1.0f));
                ImGui::TextWrapped("%s %s", i.error ? "Error:" : "Warning:", i.text.c_str());
                ImGui::PopStyleColor();
            }
            // One-click repair for the most common mistake: a lens too thin for its curvature.
            if (s.selectedLens >= 0 && s.selectedLens < static_cast<int>(els.size()) && EdgeThickness(els[s.selectedLens]) < 0.3) {
                if (ImGui::Button("Fix thickness of selected lens")) {
                    Element& fix = els[s.selectedLens];
                    fix.centerThickness = MinThicknessForEdge(fix, 0.8);
                    Touch(s);
                }
            }
        }
    }
    ImGui::End();
}

}
