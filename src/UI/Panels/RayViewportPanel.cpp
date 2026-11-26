
// How to draw a ray in a window, step by step:
//   1. Reserve a rectangle on screen (InvisibleButton) so we can read mouse input over it.
//   2. Get the window's DrawList - ImGui's "pen". Everything we draw is just lines/shapes in pixels.
//   3. Convert each world point (z, y in mm) to a pixel with ViewTransform2D::WorldToScreen.
//   4. dl->AddLine(pixelA, pixelB, colour, thickness)   <-- that IS the ray.
#include "UI/Panels/Panels.h"
#include <imgui.h>
#include <cmath>
#include <cstdio>
#include <vector>

#include "Rendering/Viewports/ViewTransform2D.h"
#include "UI/Controls/LensDraw.h"
#include "Optics/Lens/lens.h"
#include "Optics/OpticsCore.h"

#include "UI/Controls/LensEditorPanel.h"

namespace ls::ui {
    namespace {

        constexpr double kLensThicknessMm = 2.0;
        constexpr double kLensSemiDiameterMm = 30.0;

        // Sensor position and size (world coordinates in mm).

        bool sensorDragging = false;

        ImVec2 ToImVec(P2 p) { return ImVec2(static_cast<float>(p.x), static_cast<float>(p.y)); }

        // Grid spacing that looks like 1, 2, 5, 10, 20, 50... mm
        double NiceStep(double target) {
            const double p = std::pow(10.0, std::floor(std::log10(target)));
            const double f = target / p;
            const double n = f < 1.5 ? 1.0 : f < 3.5 ? 2.0 : f < 7.5 ? 5.0 : 10.0;
            return n * p;
        }

        void DrawGrid(ImDrawList* dl, const ViewTransform2D& view, P2 vc, ImVec2 p0, ImVec2 p1) {
            const P2 topLeft = view.ScreenToWorld({ p0.x, p0.y }, vc);
            const P2 bottomRight = view.ScreenToWorld({ p1.x, p1.y }, vc);
            const double zMin = topLeft.x, zMax = bottomRight.x;
            const double yMax = topLeft.y, yMin = bottomRight.y;

            const double step = NiceStep(80.0 / view.pixelsPerMm);
            const ImU32 gridCol = IM_COL32(255, 255, 255, 22);
            const ImU32 textCol = IM_COL32(150, 150, 160, 255);
            char buf[32];

            for (long i = static_cast<long>(std::ceil(zMin / step)); i <= static_cast<long>(std::floor(zMax / step)); ++i) {
                const double z = i * step;
                const ImVec2 a = ToImVec(view.WorldToScreen({ z, yMax }, vc));
                const ImVec2 b = ToImVec(view.WorldToScreen({ z, yMin }, vc));
                dl->AddLine(a, b, gridCol, 1.0f);
                std::snprintf(buf, sizeof buf, "%g", z);
                dl->AddText(ImVec2(a.x + 3, p1.y - 16), textCol, buf);
            }
            for (long i = static_cast<long>(std::ceil(yMin / step)); i <= static_cast<long>(std::floor(yMax / step)); ++i) {
                const double y = i * step;
                const ImVec2 a = ToImVec(view.WorldToScreen({ zMin, y }, vc));
                const ImVec2 b = ToImVec(view.WorldToScreen({ zMax, y }, vc));
                dl->AddLine(a, b, gridCol, 1.0f);
                std::snprintf(buf, sizeof buf, "%g", y);
                dl->AddText(ImVec2(p0.x + 4, a.y - 14), textCol, buf);
            }

            // Optical axis (y = 0) - drawn on top of the grid, brighter
            const ImVec2 ax0 = ToImVec(view.WorldToScreen({ zMin, 0.0 }, vc));
            const ImVec2 ax1 = ToImVec(view.WorldToScreen({ zMax, 0.0 }, vc));
            dl->AddLine(ax0, ax1, IM_COL32(130, 130, 145, 255), 1.5f);
        }

        void DrawSensor(ImDrawList* dl, const ViewTransform2D& view, P2 vc, bool hovered) {
            ImGuiIO& io = ImGui::GetIO();

            ImVec2 center = ToImVec(view.WorldToScreen({ sensorZ, sensorY }, vc));
            ImVec2 top = ToImVec(view.WorldToScreen({ sensorZ, sensorY + sensorHalfHeight }, vc));
            ImVec2 bottom = ToImVec(view.WorldToScreen({ sensorZ, sensorY - sensorHalfHeight }, vc));

            bool over = hovered &&
                std::abs(io.MousePos.x - center.x) < 10.0f &&
                io.MousePos.y >= top.y - 5.0f &&
                io.MousePos.y <= bottom.y + 5.0f;

            if (over && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                sensorDragging = true;

            if (sensorDragging) {
                if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                    P2 mouse = view.ScreenToWorld({ io.MousePos.x, io.MousePos.y }, vc);
                    sensorZ = mouse.x;
                    sensorY = mouse.y;
                }
                else {
                    sensorDragging = false;
                }
            }

            center = ToImVec(view.WorldToScreen({ sensorZ, sensorY }, vc));
            top = ToImVec(view.WorldToScreen({ sensorZ, sensorY + sensorHalfHeight }, vc));
            bottom = ToImVec(view.WorldToScreen({ sensorZ, sensorY - sensorHalfHeight }, vc));

            ImU32 color = sensorDragging ? IM_COL32(255, 220, 80, 255) : IM_COL32(80, 190, 255, 255);

            dl->AddLine(top, bottom, color, 4.0f);
            dl->AddCircleFilled(center, 4.0f, color);
            dl->AddText(ImVec2(center.x + 10, center.y), color, "Sensor");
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
            const P2 vc{ (p0.x + p1.x) * 0.5, (p0.y + p1.y) * 0.5 };

            if (ImGui::IsItemActive() && (ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.0f) ||
                ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0.0f)))
                s.view.PanByPixels({ io.MouseDelta.x, io.MouseDelta.y });
            if (hovered && io.MouseWheel != 0.0f)
                s.view.ZoomAt({ io.MousePos.x, io.MousePos.y }, vc, std::pow(1.15, io.MouseWheel));

            // 2. Draw. PushClipRect stops anything leaking outside the canvas when zoomed in.
            dl->PushClipRect(p0, p1, true);
            dl->AddRectFilled(p0, p1, IM_COL32(18, 18, 22, 255));
            DrawGrid(dl, s.view, vc, p0, p1);

            // Lenses are drawn before the rays so the rays show on top of the glass.
            for (const lensE& lens : lensOrder)
                DrawLensElement(dl, s.view, vc, lens.x, lens.Rfe, lens.Rbe,
                    kLensThicknessMm, kLensSemiDiameterMm);

            // 3. The rays. simulateRays does its maths in WORLD millimetres (z, y) and converts to
            //    pixels itself, so we pass the start in world units - NOT screen pixels.
            std::vector<ImVec2> startPoints;
            std::vector<float> angles;
            std::vector<ImU32> colors;
            for (int i = 0; i < static_cast<int>(s.rays.size()); ++i) {
                const DisplayRay& r = s.rays[i];
                if (!r.visible) continue;

                [[maybe_unused]] const ImVec2 a = ToImVec(s.view.WorldToScreen({ r.start[0], r.start[1] }, vc));

                const ImU32 col = ImGui::ColorConvertFloat4ToU32(ImVec4(r.color[0], r.color[1], r.color[2], 1.0f));

                const double zLens = lensOrder.empty() ? r.start[0] + 100.0 : lensOrder.front().x;
                const double dist = std::max(zLens - r.start[0], 1.0);
                const double pitch = 5.0;

                for (int j = -2; j <= 2; j++) {
                    startPoints.push_back(ImVec2(r.start[0], r.start[1]));
                    angles.push_back(r.angleRad + static_cast<float>(std::atan2(j * pitch, dist)));
                    colors.push_back(col);
                }
                const bool selected = (i == s.selectedRay);

                /*DrawRayArrow(dl, a, b, col, selected ? 3.0f : 2.0f);
                dl->AddCircleFilled(a, selected ? 5.0f : 3.5f, col);
                if (selected) dl->AddCircle(a, 8.0f, IM_COL32(255, 255, 255, 140), 0, 1.5f);*/
            }

            ls::simulateRays(dl, s.view, vc, startPoints, angles, colors);

            // Draw draggable sensor.
            DrawSensor(dl, s.view, vc, hovered);

            dl->PopClipRect();

            // 4. Cursor readout in world units (uses the inverse transform).
            if (hovered) {
                const P2 w = s.view.ScreenToWorld({ io.MousePos.x, io.MousePos.y }, vc);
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
            ImGui::TextDisabled("%.1f px/mm   |   wheel: zoom   middle/right drag: pan", s.view.pixelsPerMm);

            const ImVec2 size = ImGui::GetContentRegionAvail();
            if (size.x > 20.0f && size.y > 20.0f) DrawCanvas(s, size);
        }
        ImGui::End();
    }

}
