#include "UI/Controls/LensDraw.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace ls::ui {
    namespace {

        constexpr int    kSegments = 48;      // samples per surface
        constexpr double kMinEdge = 0.4;     // mm of glass kept at the thinnest point of the rim
        constexpr double kFlat = 1e9;

        bool IsFlat(double R) { return std::abs(R) < 1e-9 || std::abs(R) > kFlat; }

        // Sag of a spherical surface: how far the surface sits from its vertex plane at height y.
        //   z(y) = c*y^2 / (1 + sqrt(1 - c^2*y^2)),  c = 1/R.  Positive R curves toward +z.
        double Sag(double R, double y) {
            if (IsFlat(R)) return 0.0;
            const double c = 1.0 / R;
            const double s = 1.0 - c * c * y * y;
            return c * y * y / (1.0 + std::sqrt(std::max(s, 0.0)));
        }

        ImVec2 ToScreen(const ViewTransform2D& view, P2 vc, double z, double y) {
            const P2 s = view.WorldToScreen({ z, y }, vc);
            return ImVec2(static_cast<float>(s.x), static_cast<float>(s.y));
        }

    }

    void DrawLensElement(ImDrawList* dl, const ViewTransform2D& view, P2 vc,
        double z, double frontRadius, double rearRadius,
        double centerThickness, double semiDiameter, const LensStyle& style) {
        // A sphere of radius R can't be taller than R, so keep the edge height inside both radii.
        double h = semiDiameter;
        if (!IsFlat(frontRadius)) h = std::min(h, 0.98 * std::abs(frontRadius));
        if (!IsFlat(rearRadius))  h = std::min(h, 0.98 * std::abs(rearRadius));
        if (h <= 0.0) return;

        // Make the thickness big enough that the front and rear curves never cross.
        double needed = 0.0;
        for (int i = 0; i <= kSegments; ++i) {
            const double y = -h + 2.0 * h * i / kSegments;
            needed = std::max(needed, Sag(frontRadius, y) - Sag(rearRadius, y));
        }
        const double t = std::max(centerThickness, needed + kMinEdge);
        const double zf = z - 0.5 * t;      // front vertex
        const double zr = z + 0.5 * t;      // rear vertex

        std::vector<ImVec2> front, rear;
        front.reserve(kSegments + 1);
        rear.reserve(kSegments + 1);
        for (int i = 0; i <= kSegments; ++i) {
            const double y = -h + 2.0 * h * i / kSegments;       // bottom -> top
            front.push_back(ToScreen(view, vc, zf + Sag(frontRadius, y), y));
            rear.push_back(ToScreen(view, vc, zr + Sag(rearRadius, y), y));
        }

        // Fill with thin quads between the two curves. This works for any shape (convex, concave,
        // meniscus). Anti-aliasing is switched off for the fill so quad seams don't show.
        const ImDrawListFlags oldFlags = dl->Flags;
        dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;
        for (int i = 0; i < kSegments; ++i)
            dl->AddQuadFilled(front[i], front[i + 1], rear[i + 1], rear[i], style.fill);
        dl->Flags = oldFlags;

        // Outline: both surfaces plus the top and bottom rim.
        dl->AddPolyline(front.data(), kSegments + 1, style.outline, ImDrawFlags_None, style.lineWidth);
        dl->AddPolyline(rear.data(), kSegments + 1, style.outline, ImDrawFlags_None, style.lineWidth);
        dl->AddLine(front.front(), rear.front(), style.outline, style.lineWidth);
        dl->AddLine(front.back(), rear.back(), style.outline, style.lineWidth);
    }

}
