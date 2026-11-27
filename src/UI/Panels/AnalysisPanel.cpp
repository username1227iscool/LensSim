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
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Fraction of the first lens's semi-diameter the test beam fills.\nStopping down reduces spherical aberration.");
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
            Row("f-number", "f/%.2f", a.fNumber, "Focal length divided by the beam diameter.");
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
}

void DrawPlots(const AnalysisResult& a) {
    if (!a.valid || !a.converging || a.rayHeight.empty()) return;
    const ImPlotAxisFlags fit = ImPlotAxisFlags_AutoFit;

    if (ImGui::BeginTabBar("analysisTabs")) {
        if (ImGui::BeginTabItem("Spherical aberration")) {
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
            if (ImPlot::BeginPlot("Where each ray lands on the paraxial focus plane", ImVec2(-1, -1))) {
                ImPlot::SetupAxes("Ray height at the lens (mm)", "Landing height at paraxial focus (mm)", fit, fit);
                ImPlot::PlotLine("transverse aberration", a.rayHeight.data(), a.tsa.data(), static_cast<int>(a.rayHeight.size()));
                ImPlot::EndPlot();
            }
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
            DrawPlots(a);
            ImGui::EndChild();
        } else {
            DrawSummary(s, a);
            DrawPlots(a);
        }
    }
    ImGui::End();
}

}
