// Lens Editor: add, duplicate, delete and edit the lenses in lensOrder.
//
// Conventions (same as the viewport and ApplyTransform):
//   * lens.x    = position along the optical axis in mm (rays get bent here)
//   * lens.Rfe  = front radius, lens.Rbe = rear radius, in mm.
//     A radius is POSITIVE when its centre of curvature is on the RIGHT of the surface.
//     Biconvex = front +, rear -.   A flat surface is stored as 1e9 (never 0 - that divides by zero).
//   * lensOrder must stay sorted front-to-back by x; this panel re-sorts after every edit.
#include "UI/Panels/Panels.h"
#include "Optics/Lens/lens.h"          // lensE and lensOrder (use whichever header declares lensOrder)
#include "Core/Log/Log.h"             // LS_INFO: every edit is logged so you can see it happen
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <utility>
#include <vector>

namespace ls::ui {
    namespace {

        constexpr double kFlatRadius = 1e9;
        constexpr double kDefaultIndex = 1.5168;      // N-BK7

        bool IsFlat(double R) { return std::abs(R) >= 0.999 * kFlatRadius; }
        double Curvature(double R) { return IsFlat(R) ? 0.0 : 1.0 / R; }

        struct GlassPreset { const char* name; double n; };
        // Approximate indices at 587.6 nm (d-line).
        constexpr GlassPreset kGlass[] = {
            {"Fused silica", 1.4585}, {"PMMA (acrylic)", 1.4918}, {"N-BK7", 1.5168},
            {"Polycarbonate", 1.5855}, {"F2 flint", 1.6200}, {"Sapphire", 1.7682}, {"N-SF11 dense flint", 1.7847},
        };

        // A DragScalar that works whatever numeric type the lens struct uses (float, double, ...).
        template <class T>
        bool DragValue(const char* label, T& v, float speed, double lo, double hi, const char* fmt) {
            double d = static_cast<double>(v);
            if (ImGui::DragScalar(label, ImGuiDataType_Double, &d, speed, &lo, &hi, fmt)) {
                v = static_cast<T>(d);
                return true;
            }
            return false;
        }

        // Radius editor: "Flat" checkbox, value, and a button to flip convex <-> concave.
        template <class T>
        bool RadiusField(const char* id, const char* label, T& R, double radiusWhenUnflattened) {
            bool changed = false;
            ImGui::PushID(id);
            bool flat = IsFlat(static_cast<double>(R));
            if (ImGui::Checkbox("Flat", &flat)) {
                R = static_cast<T>(flat ? kFlatRadius : radiusWhenUnflattened);
                changed = true;
            }
            ImGui::SameLine();
            if (flat) {
                ImGui::TextDisabled("%s: flat", label);
            }
            else {
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 34.0f);
                if (DragValue(label, R, 0.5f, -5000.0, 5000.0, "%.2f mm")) {
                    if (std::abs(static_cast<double>(R)) < 1.0)               // radius 0 is not allowed
                        R = static_cast<T>(R < 0 ? -1.0 : 1.0);
                    changed = true;
                }
                ImGui::SameLine();
                if (ImGui::Button("+/-")) { R = static_cast<T>(-static_cast<double>(R)); changed = true; }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Flip sign (convex <-> concave)");
            }
            ImGui::PopID();
            return changed;
        }

        const char* ShapeName(const lensE& L) {
            const double rf = static_cast<double>(L.Rfe), rr = static_cast<double>(L.Rbe);
            const bool ff = IsFlat(rf), rf_flat = IsFlat(rr);
            if (ff && rf_flat) return "flat plate";
            const bool frontConvex = rf > 0.0;        // centre of curvature on the right
            const bool rearConvex = rr < 0.0;        // centre of curvature on the left
            if (ff)      return rearConvex ? "plano-convex" : "plano-concave";
            if (rf_flat) return frontConvex ? "plano-convex" : "plano-concave";
            if (frontConvex && rearConvex)   return "biconvex";
            if (!frontConvex && !rearConvex) return "biconcave";
            return "meniscus";
        }

        struct Radii { double front, rear; };
        // Thin-lens maker's equation: 1/f = (n-1) (1/R1 - 1/R2), solved for a chosen shape.
        // For the concave shapes f is the MAGNITUDE; the resulting lens has focal length -f.
        Radii RadiiFor(int shape, double f, double n) {
            const double k = n - 1.0;
            switch (shape) {
            case 0:  return { 2.0 * k * f, -2.0 * k * f };      // biconvex
            case 1:  return { k * f,  kFlatRadius };      // plano-convex (curved side faces the light)
            case 2:  return { -2.0 * k * f,  2.0 * k * f };      // biconcave
            default: return { -k * f,  kFlatRadius };      // plano-concave
            }
        }

        // lensOrder must stay sorted by x. Returns the new index of the element that was at `selected`.
        int SortByPosition(int selected) {
            std::vector<size_t> idx(lensOrder.size());
            std::iota(idx.begin(), idx.end(), size_t{ 0 });
            std::stable_sort(idx.begin(), idx.end(),
                [](size_t a, size_t b) { return lensOrder[a].x < lensOrder[b].x; });
            if (std::is_sorted(idx.begin(), idx.end())) return selected;      // already in order

            std::vector<lensE> sorted;
            sorted.reserve(idx.size());
            int newSelected = selected;
            for (size_t p = 0; p < idx.size(); ++p) {
                sorted.push_back(lensOrder[idx[p]]);
                if (static_cast<int>(idx[p]) == selected) newSelected = static_cast<int>(p);
            }
            lensOrder = std::move(sorted);
            return newSelected;
        }

        void LogLens(const char* what, int index) {
            if (index < 0 || index >= static_cast<int>(lensOrder.size())) return;
            const lensE& l = lensOrder[index];
            LS_INFO("Lens editor: {} lens #{} -> x={:.3f} n={:.4f} Rfe={:.3f} Rbe={:.3f}  (lensOrder has {} lenses)",
                what, index + 1, static_cast<double>(l.x), static_cast<double>(l.n),
                static_cast<double>(l.Rfe), static_cast<double>(l.Rbe), lensOrder.size());
        }

    }

    void DrawLensEditor(PanelState& s) {
        if (!s.lensEditor) return;
        if (ImGui::Begin(kLensEditor, &s.lensEditor)) {
            const int count = static_cast<int>(lensOrder.size());
            if (s.selectedLens >= count) s.selectedLens = count - 1;           // list shrank elsewhere
            if (count > 0 && s.selectedLens < 0) s.selectedLens = 0;

            // ---- Add a lens from a shape + focal length ------------------------------------
            static int   shape = 0;
            static float focal = 100.0f;
            const char* shapes[] = { "Biconvex", "Plano-convex", "Biconcave", "Plano-concave" };
            ImGui::SeparatorText("Add lens");
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);
            ImGui::Combo("Shape", &shape, shapes, 4);
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);
            ImGui::DragFloat("Focal length (mm)", &focal, 1.0f, 5.0f, 5000.0f, "%.1f");
            if (shape >= 2) ImGui::TextDisabled("Concave shapes give a negative focal length.");
            if (ImGui::Button("Add lens")) {
                lensE l{};
                const Radii r = RadiiFor(shape, focal, kDefaultIndex);
                l.x = lensOrder.empty() ? 0.0 : static_cast<double>(lensOrder.back().x) + 40.0;
                l.n = kDefaultIndex;
                l.Rfe = r.front;
                l.Rbe = r.rear;
                lensOrder.push_back(l);
                s.selectedLens = static_cast<int>(lensOrder.size()) - 1;
                LogLens("added", s.selectedLens);
            }

            // ---- The list ---------------------------------------------------------------------
            ImGui::SeparatorText("Lenses (front to back)");
            if (lensOrder.empty()) ImGui::TextDisabled("No lenses yet. Add one above.");
            for (int i = 0; i < static_cast<int>(lensOrder.size()); ++i) {
                char label[96];
                std::snprintf(label, sizeof label, "Lens %d  -  %s   z = %.1f mm", i + 1,
                    ShapeName(lensOrder[i]), static_cast<double>(lensOrder[i].x));
                if (ImGui::Selectable(label, i == s.selectedLens)) s.selectedLens = i;
            }

            const bool haveSelection = s.selectedLens >= 0 && s.selectedLens < static_cast<int>(lensOrder.size());

            ImGui::BeginDisabled(!haveSelection);
            if (ImGui::Button("Duplicate") && haveSelection) {
                lensE copy = lensOrder[s.selectedLens];
                copy.x = static_cast<double>(copy.x) + 20.0;
                lensOrder.push_back(copy);
                s.selectedLens = SortByPosition(static_cast<int>(lensOrder.size()) - 1);
                LogLens("duplicated", s.selectedLens);
            }
            ImGui::SameLine();
            const bool del = ImGui::Button("Delete");
            ImGui::EndDisabled();
            if (del && haveSelection) {                                       // erase after the list, never inside it
                LogLens("deleting", s.selectedLens);
                lensOrder.erase(lensOrder.begin() + s.selectedLens);
                s.selectedLens = lensOrder.empty() ? -1 : std::min(s.selectedLens, static_cast<int>(lensOrder.size()) - 1);
            }

            // ---- Edit the selected lens -------------------------------------------------------
            if (s.selectedLens >= 0 && s.selectedLens < static_cast<int>(lensOrder.size())) {
                lensE& L = lensOrder[s.selectedLens];
                ImGui::SeparatorText("Selected lens");

                bool edited = false;
                if (DragValue("Position z (mm)", L.x, 0.2f, -10000.0, 10000.0, "%.2f")) {
                    s.selectedLens = SortByPosition(s.selectedLens);          // keep lensOrder sorted
                    edited = true;
                }

                // The element may have moved in the list, so look it up again.
                lensE& E = lensOrder[s.selectedLens];

                edited |= DragValue("Refractive index n", E.n, 0.001f, 1.0, 3.0, "%.4f");
                if (ImGui::BeginCombo("Glass preset", "Choose...")) {
                    for (const GlassPreset& g : kGlass) {
                        char item[64];
                        std::snprintf(item, sizeof item, "%s  (n = %.4f)", g.name, g.n);
                        if (ImGui::Selectable(item)) { E.n = static_cast<decltype(E.n)>(g.n); edited = true; }
                    }
                    ImGui::EndCombo();
                }

                edited |= RadiusField("front", "Front radius", E.Rfe, 100.0);
                edited |= RadiusField("rear", "Rear radius", E.Rbe, -100.0);
                if (edited) LogLens("edited", s.selectedLens);
                ImGui::TextDisabled("+ radius: centre of curvature on the right.  Biconvex = front +, rear -.");

                // Thin-lens focal length from the maker's equation (ignores thickness).
                const double n = static_cast<double>(E.n);
                const double power = (n - 1.0) * (Curvature(static_cast<double>(E.Rfe)) -
                    Curvature(static_cast<double>(E.Rbe)));
                ImGui::Separator();
                if (std::abs(power) < 1e-9) ImGui::Text("Focal length: infinite (no focusing power)");
                else ImGui::Text("Focal length (thin lens): %.1f mm  %s", 1.0 / power,
                    power > 0 ? "(converging)" : "(diverging)");
            }

            // ---- Debug: what this panel is actually editing -----------------------------------
            if (ImGui::TreeNode("Debug: what the editor sees")) {
                ImGui::Text("lensOrder is at %p and holds %zu lenses", static_cast<const void*>(&lensOrder), lensOrder.size());
                for (size_t i = 0; i < lensOrder.size(); ++i)
                    ImGui::BulletText("[%zu] x=%.2f  n=%.4f  Rfe=%.2f  Rbe=%.2f", i,
                        static_cast<double>(lensOrder[i].x), static_cast<double>(lensOrder[i].n),
                        static_cast<double>(lensOrder[i].Rfe), static_cast<double>(lensOrder[i].Rbe));
                ImGui::TextDisabled("Compare this address with the one printed in the Ray Viewport.");
                ImGui::TreePop();
            }

            ImGui::SeparatorText("Add apature");
            if (ImGui::Button("Add apature")) {
            }

            ImGui::SeparatorText("Add sensor");

            static double sensorX = 0.0;
            static double sensorY = 0.0;

            ImGui::InputDouble("X Position", &sensorX);
            ImGui::InputDouble("Y Position", &sensorY);

            if (ImGui::Button("Add sensor")) {
                ImVec2 position(sensorX, sensorY);

                // Add your sensor using position
            }
        }
        ImGui::End();
    }

}
