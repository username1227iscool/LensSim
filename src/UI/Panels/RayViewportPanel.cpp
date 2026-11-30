// The 2D side view: grid, lenses, rays traced through the real spherical surfaces, focus markers.
//
//   1. Reserve a rectangle (InvisibleButton) so we can read mouse input over it.
//   2. Get the window's DrawList - ImGui's "pen". Everything we draw is lines/shapes in pixels.
//   3. Convert world points (z, y in mm) to pixels with ViewTransform2D::WorldToScreen.
//   4. dl->AddPolyline(...)   <-- that IS the ray.
//
// The physics is NOT in this file: Simulation/RayTracing returns the points, we only draw them.
#include "UI/Panels/Panels.h"
#include "UI/Controls/LensDraw.h"
#include "Simulation/RayTracing/Tracer.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace ls::ui {
namespace {

ImVec2 ToImVec(P2 p) { return ImVec2(static_cast<float>(p.x), static_cast<float>(p.y)); }

// Grid spacing that looks like 1, 2, 5, 10, 20, 50... mm
double NiceStep(double target) {
    const double p = std::pow(10.0, std::floor(std::log10(target)));
    const double f = target / p;
    const double n = f < 1.5 ? 1.0 : f < 3.5 ? 2.0 : f < 7.5 ? 5.0 : 10.0;
    return n * p;
}

void DrawGrid(ImDrawList* dl, const ViewTransform2D& view, P2 vc, ImVec2 p0, ImVec2 p1) {
    const P2 topLeft     = view.ScreenToWorld({p0.x, p0.y}, vc);   // world coords of the corners
    const P2 bottomRight = view.ScreenToWorld({p1.x, p1.y}, vc);
    const double zMin = topLeft.x,     zMax = bottomRight.x;
    const double yMax = topLeft.y,     yMin = bottomRight.y;      // y flips: top of screen = larger y

    const double step = NiceStep(80.0 / view.pixelsPerMm);        // aim for ~80 px between lines
    const ImU32 gridCol = IM_COL32(255, 255, 255, 22);
    const ImU32 textCol = IM_COL32(150, 150, 160, 255);
    char buf[32];

    for (long i = static_cast<long>(std::ceil(zMin / step)); i <= static_cast<long>(std::floor(zMax / step)); ++i) {
        const double z = i * step;
        const ImVec2 a = ToImVec(view.WorldToScreen({z, yMax}, vc));
        const ImVec2 b = ToImVec(view.WorldToScreen({z, yMin}, vc));
        dl->AddLine(a, b, gridCol, 1.0f);
        std::snprintf(buf, sizeof buf, "%g", z);
        dl->AddText(ImVec2(a.x + 3, p1.y - 16), textCol, buf);
    }
    for (long i = static_cast<long>(std::ceil(yMin / step)); i <= static_cast<long>(std::floor(yMax / step)); ++i) {
        const double y = i * step;
        const ImVec2 a = ToImVec(view.WorldToScreen({zMin, y}, vc));
        const ImVec2 b = ToImVec(view.WorldToScreen({zMax, y}, vc));
        dl->AddLine(a, b, gridCol, 1.0f);
        std::snprintf(buf, sizeof buf, "%g", y);
        dl->AddText(ImVec2(p0.x + 4, a.y - 14), textCol, buf);
    }

    // Optical axis (y = 0) - drawn on top of the grid, brighter
    const ImVec2 ax0 = ToImVec(view.WorldToScreen({zMin, 0.0}, vc));
    const ImVec2 ax1 = ToImVec(view.WorldToScreen({zMax, 0.0}, vc));
    dl->AddLine(ax0, ax1, IM_COL32(130, 130, 145, 255), 1.5f);
}

ImU32 WithAlpha(ImU32 col, int alpha) { return (col & 0x00FFFFFF) | (static_cast<ImU32>(alpha) << 24); }

// A vertical marker line across the whole canvas with a label.
void DrawFocusMarker(ImDrawList* dl, const ViewTransform2D& view, P2 vc, ImVec2 p0, ImVec2 p1,
                     double z, ImU32 col, const char* label, float labelRow) {
    const float x = ToImVec(view.WorldToScreen({z, 0.0}, vc)).x;
    if (x < p0.x || x > p1.x) return;
    dl->AddLine(ImVec2(x, p0.y), ImVec2(x, p1.y), col, 1.0f);
    dl->AddText(ImVec2(x + 4, p0.y + 22 + labelRow * 14), col, label);
}

void DrawCanvas(PanelState& s, ImVec2 size) {
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    // 1. Reserve the rectangle. Middle or right mouse = pan, wheel = zoom.
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const ImVec2 p1(p0.x + size.x, p0.y + size.y);
    ImGui::InvisibleButton("##rayCanvas", size,
                           ImGuiButtonFlags_MouseButtonMiddle | ImGuiButtonFlags_MouseButtonRight);
    const bool hovered = ImGui::IsItemHovered();
    const P2 vc{(p0.x + p1.x) * 0.5, (p0.y + p1.y) * 0.5};    // pixel position of the view centre

    if (ImGui::IsItemActive() && (ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.0f) ||
                                  ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0.0f)))
        s.view.PanByPixels({io.MouseDelta.x, io.MouseDelta.y});
    if (hovered && io.MouseWheel != 0.0f)
        s.view.ZoomAt({io.MousePos.x, io.MousePos.y}, vc, std::pow(1.15, io.MouseWheel));

    // 2. Draw. PushClipRect stops anything leaking outside the canvas when zoomed in.
    dl->PushClipRect(p0, p1, true);
    dl->AddRectFilled(p0, p1, IM_COL32(18, 18, 22, 255));
    DrawGrid(dl, s.view, vc, p0, p1);

    // Lenses, drawn at their true thickness. The selected one is highlighted.
    for (int i = 0; i < static_cast<int>(s.design.elements.size()); ++i) {
        const Element& e = s.design.elements[i];
        LensStyle style;
        style.exactThickness = true;
        if (i == s.selectedLens) {
            style.fill      = IM_COL32(255, 210, 90, 60);
            style.outline   = IM_COL32(255, 210, 90, 255);
            style.lineWidth = 2.5f;
        }
        DrawLensElement(dl, s.view, vc, e.z, e.frontRadius, e.rearRadius, e.centerThickness, e.semiDiameter, style);
    }

    // The aperture stop: two bars with a gap between them. Rays outside the gap are blocked.
    if (s.design.stop.enabled) {
        const double zs = s.design.stop.z, sd = s.design.stop.semiDiameter, bar = 8.0;
        const ImU32 col = IM_COL32(240, 140, 60, 255);
        const ImVec2 a0 = ToImVec(s.view.WorldToScreen({zs,  sd}, vc)), a1 = ToImVec(s.view.WorldToScreen({zs,  sd + bar}, vc));
        const ImVec2 b0 = ToImVec(s.view.WorldToScreen({zs, -sd}, vc)), b1 = ToImVec(s.view.WorldToScreen({zs, -sd - bar}, vc));
        dl->AddLine(a0, a1, col, 4.0f);
        dl->AddLine(b0, b1, col, 4.0f);
        dl->AddText(ImVec2(a1.x + 5, a1.y - 4), col, "stop");
    }

    // Focus markers from the analysis (collimated beam, on axis).
    const AnalysisResult& an = s.analysisResult;
    if (s.showFocusMarkers && an.valid && an.converging) {
        DrawFocusMarker(dl, s.view, vc, p0, p1, an.paraxialFocusZ, IM_COL32(150, 150, 165, 220), "paraxial focus", 0.0f);
        if (!an.planeZ.empty())
            DrawFocusMarker(dl, s.view, vc, p0, p1, an.bestFocusZ, IM_COL32(255, 220, 90, 230), "best focus", 1.0f);
    }

    // 3. The rays: build each ray, trace it through the real surfaces, draw the returned points.
    const std::vector<SurfaceRecord> surfaces = BuildSurfaces(s.design);
    const double zRight = s.view.ScreenToWorld({p1.x, p1.y}, vc).x + 5.0;      // draw rays out to the screen edge
    const double firstVertexZ = surfaces.empty() ? 0.0 : surfaces.front().vertexZ;
    const double beamHalfHeight = (surfaces.empty() ? 10.0 : surfaces.front().semiDiameter) * s.beamFill;
    const int m = std::max(0, (s.raysPerSource - 1) / 2);

    std::vector<ImVec2> pts;
    for (int i = 0; i < static_cast<int>(s.rays.size()); ++i) {
        const DisplayRay& src = s.rays[i];
        if (!src.visible) continue;
        const ImU32 col = ImGui::ColorConvertFloat4ToU32(ImVec4(src.color[0], src.color[1], src.color[2], 1.0f));
        const bool selected = (i == s.selectedRay);
        const float thickness = selected ? 2.0f : 1.5f;

        for (int k = -m; k <= m; ++k) {
            const double frac = (m == 0) ? 0.0 : static_cast<double>(k) / m;      // -1 .. +1 across the beam
            Ray ray;
            double angle = src.angleRad;
            if (s.beamMode == BeamMode::Collimated) {
                // Parallel rays, spread across the aperture, all travelling at the same angle.
                ray.origin = Vec3(0.0, src.start[1] + frac * beamHalfHeight, src.start[0]);
            } else {
                // One point, rays fanned out to cover the aperture.
                ray.origin = Vec3(0.0, src.start[1], src.start[0]);
                const double dist = std::max(firstVertexZ - src.start[0], 1.0);
                angle += std::atan2(frac * beamHalfHeight, dist);
            }
            ray.direction = Vec3(0.0, std::sin(angle), std::cos(angle));

            const TraceResult tr = TraceRay(surfaces, ray);

            pts.clear();
            for (const Vec3& p : tr.points) pts.push_back(ToImVec(s.view.WorldToScreen({p.z(), p.y()}, vc)));

            if (tr.status == RayStatus::Ok) {
                // Carry on in a straight line to the right-hand edge of the view.
                const Vec3& last = tr.points.back();
                const double dz = tr.direction.z();
                if (dz > 1e-9) {
                    const double t = std::max(0.0, (zRight - last.z()) / dz);
                    pts.push_back(ToImVec(s.view.WorldToScreen({last.z() + t * dz, last.y() + t * tr.direction.y()}, vc)));
                }
                dl->AddPolyline(pts.data(), static_cast<int>(pts.size()), col, ImDrawFlags_None, thickness);
            } else {
                // Blocked ray: draw it dimmer up to where it stopped, with a small cross.
                dl->AddPolyline(pts.data(), static_cast<int>(pts.size()), WithAlpha(col, 110), ImDrawFlags_None, 1.0f);
                const ImVec2 e = pts.back();
                dl->AddLine(ImVec2(e.x - 3, e.y - 3), ImVec2(e.x + 3, e.y + 3), WithAlpha(col, 200), 1.5f);
                dl->AddLine(ImVec2(e.x - 3, e.y + 3), ImVec2(e.x + 3, e.y - 3), WithAlpha(col, 200), 1.5f);
            }

            // Optional: what the small-angle approximation would have drawn for the same ray.
            if (s.showParaxial && !surfaces.empty()) {
                const ParaxialResult px = TraceParaxial(surfaces, ray.origin.z(), ray.origin.y(), std::tan(angle));
                pts.clear();
                for (const Vec2& p : px.points) pts.push_back(ToImVec(s.view.WorldToScreen({p.x(), p.y()}, vc)));
                const double t = zRight - px.finalZ;
                pts.push_back(ToImVec(s.view.WorldToScreen({zRight, px.finalHeight + px.finalSlope * t}, vc)));
                dl->AddPolyline(pts.data(), static_cast<int>(pts.size()), WithAlpha(col, 70), ImDrawFlags_None, 1.0f);
            }
        }
    }
    dl->PopClipRect();

    // 4. Cursor readout in world units (uses the inverse transform).
    if (hovered) {
        const P2 w = s.view.ScreenToWorld({io.MousePos.x, io.MousePos.y}, vc);
        char buf[64];
        std::snprintf(buf, sizeof buf, "z = %.2f mm   y = %.2f mm", w.x, w.y);
        dl->AddText(ImVec2(p0.x + 8, p0.y + 6), IM_COL32(200, 200, 210, 255), buf);
    }
}

}

void DrawRayViewport(PanelState& s) {
    if (!s.rayViewport) return;
    if (ImGui::Begin(kRayViewport, &s.rayViewport,
                     ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        if (ImGui::Button("Reset view")) s.view = ViewTransform2D{};
        ImGui::SameLine();
        ImGui::TextDisabled("%.1f px/mm   |   wheel: zoom   middle/right drag: pan   |   crosses = rays blocked by a lens rim",
                            s.view.pixelsPerMm);

        const ImVec2 size = ImGui::GetContentRegionAvail();
        if (size.x > 20.0f && size.y > 20.0f) DrawCanvas(s, size);
    }
    ImGui::End();
}

}
