#pragma once
// Draws one glass element in the 2D ray viewport, using the real front/rear surface curves.
// Pure drawing: it takes plain numbers, so it does not depend on your lens struct.
#include <imgui.h>
#include "Rendering/Viewports/ViewTransform2D.h"

namespace ls::ui {

struct LensStyle {
    ImU32 fill      = IM_COL32(110, 170, 230, 55);    // translucent glass
    ImU32 outline   = IM_COL32(160, 205, 255, 255);
    float lineWidth = 1.5f;
    bool  exactThickness = false;   // true: draw the real thickness even if the surfaces cross
};

// z               : lens position along the axis (mm) - the plane where your rays get bent
// frontRadius     : radius of the surface facing the light.  + = centre of curvature on the right
// rearRadius      : radius of the back surface.               (biconvex: front +, rear -)
// centerThickness : thickness on the axis (mm). Raised for drawing if the edges would cross, unless
//                   style.exactThickness is set.
// semiDiameter    : half the lens height (mm). Clamped so it never exceeds a surface's radius.
// A radius of 0 or > 1e9 means a flat surface.
void DrawLensElement(ImDrawList* dl, const ViewTransform2D& view, P2 vc,
                     double z, double frontRadius, double rearRadius,
                     double centerThickness, double semiDiameter,
                     const LensStyle& style = LensStyle());

}
