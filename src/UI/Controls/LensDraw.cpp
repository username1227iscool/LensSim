#include "UI/Controls/LensDraw.h"
#include "Optics/LensSystem/LensDesign.h"   // Sag(), IsFlatRadius()
#include <algorithm>
#include <cmath>
#include <vector>

namespace ls::ui {
namespace {

constexpr int    kSegments = 48;      // samples per surface
constexpr double kMinEdge  = 0.4;     // mm of glass kept at the thinnest point of the rim

ImVec2 ToScreen(const ViewTransform2D& view, P2 vc, double z, double y) {
    const P2 s = view.WorldToScreen({z, y}, vc);
    return ImVec2(static_cast<float>(s.x), static_cast<float>(s.y));
}

}

void DrawLensElement(ImDrawList* dl, const ViewTransform2D& view, P2 vc,
                     double z, double frontRadius, double rearRadius,
                     double centerThickness, double semiDiameter, const LensStyle& style) {
    // A sphere of radius R can't be taller than R, so keep the edge height inside both radii.
    double h = semiDiameter;
    if (!IsFlatRadius(frontRadius)) h = std::min(h, 0.999 * std::abs(frontRadius));
    if (!IsFlatRadius(rearRadius))  h = std::min(h, 0.999 * std::abs(rearRadius));
    if (h <= 0.0) return;

    // Make the thickness big enough that the front and rear curves never cross.
    double needed = 0.0;
    for (int i = 0; i <= kSegments; ++i) {
        const double y = -h + 2.0 * h * i / kSegments;
        needed = std::max(needed, Sag(frontRadius, y) - Sag(rearRadius, y));
    }
    const double t  = style.exactThickness ? centerThickness : std::max(centerThickness, needed + kMinEdge);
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
    dl->AddPolyline(rear.data(),  kSegments + 1, style.outline, ImDrawFlags_None, style.lineWidth);
    dl->AddLine(front.front(), rear.front(), style.outline, style.lineWidth);
    dl->AddLine(front.back(),  rear.back(),  style.outline, style.lineWidth);
}

}
