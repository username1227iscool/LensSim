// Analysis tool: numbers and plots for a collimated beam on the axis (object at infinity).
// The maths lives in Simulation/Analysis; this file only shows the results.
#include "UI/Panels/Panels.h"
#include "Core/Log/Log.h"
#include <imgui.h>
#include <implot.h>

#include <cmath>
#include <cstdio>
#include <fstream>

namespace ls::ui {
namespace {

void Row(const char* label, const char* fmt, double value, const char* hint = nullptr) {
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::TextUnformatted(label);
    if (hint && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", hint);
    ImGui::TableSetColumnIndex(1);
    ImGui::Text(fmt, value);
}

void DrawSummary(PanelState& s, const AnalysisResult& a) {
    AnalysisSettings& cfg = s.analysisSettings;
    ImGui::SetNextItemWidth(140);
    ImGui::SliderInt("Rays", &cfg.rayCount, 11, 301);
    ImGui::SameLine();
    float frac = static_cast<float>(cfg.apertureFraction);
    ImGui::SetNextItemWidth(140);
    if (ImGui::SliderFloat("Aperture used", &frac, 0.1f, 1.0f, "%.2f")) cfg.apertureFraction = frac;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Fraction of the full entrance pupil the test beam fills.\nStopping down reduces spherical aberration.");
    ImGui::SameLine();
    if (ImGui::Button("Export CSV") && a.valid && !a.rayHeight.empty()) {
        std::filesystem::path dir = UserLensDirectory();
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        const std::string stem = s.currentFile.empty() ? "analysis" : s.currentFile.stem().string() + "_analysis";
        const std::filesystem::path out = dir / (stem + ".csv");
        std::ofstream f(out, std::ios::trunc);
        if (f) { f << AnalysisToCsv(a); SetStatus(s, "Exported " + out.filename().string()); LS_INFO("Exported analysis to {}", out.string()); }
        else SetStatus(s, "Could not write " + out.filename().string());
    }

    if (!a.message.empty()) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "%s", a.message.c_str());
    if (!a.valid) return;

    if (ImGui::BeginTable("summary", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        Row("Effective focal length", "%.2f mm", a.efl);
        if (a.converging) {
            Row("Back focal length", "%.2f mm", a.bfl, "Distance from the last surface to the paraxial focus.");
            Row("f-number", "f/%.2f", a.fNumber, "Focal length divided by the diameter of the beam used.");
            Row("Entrance pupil radius", "%.2f mm", a.pupilRadius,
                "Largest on-axis ray that gets past every lens rim and the aperture stop.");
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0); ImGui::TextUnformatted("Pupil limited by");
            ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(a.limitedBy.c_str());
            Row("Paraxial focus at z", "%.2f mm", a.paraxialFocusZ, "Where rays near the axis meet.");
            Row("Best focus at z", "%.2f mm", a.bestFocusZ, "Plane with the smallest RMS spot (circle of least confusion).");
            Row("Best focus shift", "%+.3f mm", a.bestFocusZ - a.paraxialFocusZ);
            Row("Edge-ray focus error (LSA)", "%+.3f mm", a.marginalLsa,
                "Longitudinal spherical aberration of the outermost ray.\nNegative: edge rays focus in front of the paraxial focus.");
            Row("Edge-ray miss at paraxial focus", "%+.3f mm", a.marginalTsa,
                "Transverse aberration: how far the outermost ray lands from the axis\non the paraxial focus plane.");
            Row("RMS spot radius at paraxial focus", "%.4f mm", a.paraxialRms);
            Row("RMS spot radius at best focus", "%.4f mm", a.bestRms);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0); ImGui::TextUnformatted("Rays through the lens");
            ImGui::TableSetColumnIndex(1); ImGui::Text("%d of %d", a.raysPassed, a.raysTraced);
        }
        ImGui::EndTable();
    }

    // Plain-English reading of the numbers above.
    const std::vector<std::string> lines = Interpret(a);
    if (!lines.empty() && ImGui::CollapsingHeader("What this lens shows", ImGuiTreeNodeFlags_DefaultOpen)) {
        for (const std::string& l : lines) {
            ImGui::Bullet();
            ImGui::TextWrapped("%s", l.c_str());
        }
    }
}

void Guide(const char* title, const char* text) {
    if (ImGui::CollapsingHeader(title)) ImGui::TextWrapped("%s", text);
}

unsigned long long FieldKey(const PanelState& s) {
    unsigned long long h = DesignHash(s.design);
    auto mix = [&](double v) { h ^= std::hash<double>{}(v) + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); };
    mix(s.fieldSettings.maxFieldDeg); mix(s.fieldSettings.fieldCount); mix(s.fieldSettings.pupilGrid); mix(s.fieldSettings.apertureFraction);
    return h;
}

void DrawFieldTab(PanelState& s) {
    FieldSettings& fc = s.fieldSettings;
    float maxDeg = static_cast<float>(fc.maxFieldDeg);
    ImGui::SetNextItemWidth(160);
    if (ImGui::SliderFloat("Max field angle (deg)", &maxDeg, 1.0f, 80.0f, "%.0f")) fc.maxFieldDeg = maxDeg;
    ImGui::SameLine();
    ImGui::SetNextItemWidth(110);
    ImGui::SliderInt("Pupil grid", &fc.pupilGrid, 5, 15);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Rays per side across the pupil. More = smoother, slower.");

    const unsigned long long key = FieldKey(s);
    if (key != s.fieldKey) {                               // recompute only when something changed
        s.fieldResult = AnalyzeField(s.design, fc);
        s.fieldKey = key;
    }
    const FieldResult& f = s.fieldResult;
    if (!f.valid) {
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "%s", f.message.empty() ? "Needs a lens that forms a real focus." : f.message.c_str());
        return;
    }
    Guide("How to read these graphs",
          "Left graph - sharpness across the picture. Horizontal: how far from the centre of the picture (0 = middle, right = corner). "
          "Vertical: blur size, lower is sharper. A line that climbs means the corners are softer than the centre. A flat low line is the "
          "mark of a well-corrected lens. Breaks in the line mean no light gets through at that angle.\n\n"
          "Right graph - image geometry. Vertical: how far from the centre a point at that angle lands on the sensor. The thin reference "
          "curves are famous lens types: 'rectilinear' is a normal lens (straight lines stay straight), the others are fisheye mappings. "
          "If your line sits BELOW the rectilinear curve, straight edges bow outward (barrel distortion). Above it: pincushion.\n\n"
          "Also check the light lost at the corner (printed below): rims and aperture geometry block part of an angled beam (vignetting).");
    if (!f.vignettedPct.empty())
        ImGui::TextDisabled("At %.0f deg: blur %.1f um, distortion %+.2f %%, %.0f %% of the beam lost.", f.fieldDeg.back(),
                            f.rmsRadius.back() * 1000.0, f.distortionPct.back(), f.vignettedPct.back());

    const ImPlotAxisFlags fit = ImPlotAxisFlags_AutoFit;
    const float w = ImGui::GetContentRegionAvail().x * 0.5f - 4.0f;
    std::vector<double> um(f.rmsRadius.size());
    for (size_t i = 0; i < um.size(); ++i) um[i] = f.rmsRadius[i] * 1000.0;
    if (ImPlot::BeginPlot("Blur vs field angle", ImVec2(w, -1))) {
        ImPlot::SetupAxes("Field angle (deg)", "RMS blur radius (um)", fit, fit);
        ImPlot::PlotLine("blur", f.fieldDeg.data(), um.data(), static_cast<int>(um.size()));
        ImPlot::EndPlot();
    }
    ImGui::SameLine();
    if (ImPlot::BeginPlot("Image height vs field angle", ImVec2(-1, -1))) {
        ImPlot::SetupAxes("Field angle (deg)", "Height on the sensor (mm)", fit, fit);
        const int n = static_cast<int>(f.fieldDeg.size());
        ImPlot::PlotLine("this lens", f.fieldDeg.data(), f.imageHeight.data(), n);
        ImPlot::PlotLine("rectilinear (normal)", f.fieldDeg.data(), f.rectilinear.data(), n);
        ImPlot::PlotLine("equidistant (fisheye)", f.fieldDeg.data(), f.equidistant.data(), n);
        ImPlot::PlotLine("equisolid (fisheye)", f.fieldDeg.data(), f.equisolid.data(), n);
        ImPlot::EndPlot();
    }
}

void DrawPlots(PanelState& s, const AnalysisResult& a) {
    if (!a.valid || !a.converging || a.rayHeight.empty()) return;
    const ImPlotAxisFlags fit = ImPlotAxisFlags_AutoFit;

    if (ImGui::BeginTabBar("analysisTabs")) {
        if (ImGui::BeginTabItem("Spherical aberration")) {
            Guide("How to read this graph",
                  "Each point is one ray. Vertical: where the ray entered the lens (0 = centre, top = the edge of the beam). Horizontal: where that "
                  "ray crosses the optical axis, measured from the paraxial focus (the vertical line at 0).\n\n"
                  "- A line sitting on 0: every ray meets at one point. Perfect.\n"
                  "- A line leaning LEFT: the outer rays focus IN FRONT of the central ones (undercorrected, typical of a single positive lens). Leaning right: behind.\n"
                  "- A smooth curve that bends further the higher you go: normal aberration that grows with aperture. Stopping down removes the top of the "
                  "curve, so the part left is much closer to 0.\n"
                  "- An S-shaped line that crosses 0: the designer has balanced different zones against each other. The blur stays small even though no "
                  "single ray is perfect.");
            if (ImPlot::BeginPlot("Longitudinal spherical aberration", ImVec2(-1, -1))) {
                ImPlot::SetupAxes("Focus error: crossing - paraxial focus (mm)", "Ray height at the lens (mm)", fit, fit);
                ImPlot::PlotLine("real rays", a.lsa.data(), a.rayHeight.data(), static_cast<int>(a.rayHeight.size()));
                const double zero = 0.0;
                ImPlot::PlotInfLines("paraxial focus", &zero, 1);
                ImPlot::EndPlot();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Through focus")) {
            Guide("How to read this graph",
                  "Imagine sliding the sensor back and forth. Horizontal: the sensor position. Vertical: the size of the blur spot there (lower = sharper).\n\n"
                  "- The lowest point is the best focus. The distance from the grey paraxial line to the yellow best-focus line is how much refocusing helps "
                  "(real lenses with spherical aberration focus best a little in front of the paraxial focus).\n"
                  "- How low the bottom of the curve gets is the sharpest this lens can ever be at this aperture. Compare it with the diffraction figure in "
                  "'What this lens shows'.\n"
                  "- A narrow V means focus is critical. A wide, flat bottom means a forgiving focus (large depth of focus).\n"
                  "- If the curve never gets low (a high bowl), the lens is aberration-limited.");
            if (ImPlot::BeginPlot("RMS spot radius vs. plane position", ImVec2(-1, -1))) {
                ImPlot::SetupAxes("Plane z (mm)", "RMS spot radius (mm)", fit, fit);
                ImPlot::PlotLine("RMS radius", a.planeZ.data(), a.rmsRadius.data(), static_cast<int>(a.planeZ.size()));
                ImPlot::PlotInfLines("paraxial focus", &a.paraxialFocusZ, 1);
                ImPlot::PlotInfLines("best focus", &a.bestFocusZ, 1);
                ImPlot::EndPlot();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Edge offset (transverse)")) {
            Guide("How to read this graph",
                  "Put the sensor exactly at the paraxial focus and look at where each ray lands. Horizontal: where the ray entered the lens. Vertical: its "
                  "distance from the optical axis on the sensor. This is what you would actually see as blur.\n\n"
                  "- A flat line on 0: all rays land on one point.\n"
                  "- A curve that swings away from 0 toward the edge (often cubic, like a lazy S): outer rays land far from the centre. The size of the swing at "
                  "the top is the blur radius caused by the edge rays - the 'edge offset'.\n"
                  "- It is the sideways view of the first graph: a ray that crosses the axis early (negative focus error) lands off to one side here.");
            if (ImPlot::BeginPlot("Where each ray lands on the paraxial focus plane", ImVec2(-1, -1))) {
                ImPlot::SetupAxes("Ray height at the lens (mm)", "Landing height at paraxial focus (mm)", fit, fit);
                ImPlot::PlotLine("transverse aberration", a.rayHeight.data(), a.tsa.data(), static_cast<int>(a.rayHeight.size()));
                ImPlot::EndPlot();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Off-axis (field)")) {
            DrawFieldTab(s);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

}

void DrawAnalysis(PanelState& s) {
    if (!s.analysis) return;
    if (ImGui::Begin(kAnalysis, &s.analysis)) {
        const AnalysisResult& a = s.analysisResult;
        // Summary on the left, plots on the right (stacked when the panel is narrow).
        if (ImGui::GetContentRegionAvail().x > 700.0f) {
            ImGui::BeginChild("summaryPane", ImVec2(ImGui::GetContentRegionAvail().x * 0.42f, 0), ImGuiChildFlags_None);
            DrawSummary(s, a);
            ImGui::EndChild();
            ImGui::SameLine();
            ImGui::BeginChild("plotPane", ImVec2(0, 0), ImGuiChildFlags_None);
            DrawPlots(s, a);
            ImGui::EndChild();
        } else {
            DrawSummary(s, a);
            DrawPlots(s, a);
        }
    }
    ImGui::End();
}

}
