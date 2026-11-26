#pragma once
// Maps between WORLD coordinates (millimetres) and SCREEN coordinates (pixels).
//
//   World:  z = horizontal (optical axis, light travels left -> right)
//           y = vertical   (UP is positive)
//   Screen: x = right, y = DOWN  (how every UI library works)
//
// So the only "trick" is flipping y. The view is defined by which world point sits at
// the centre of the viewport (centerZ, centerY) and the zoom (pixelsPerMm).
// Header-only, no ImGui/OpenGL dependency, so it can be unit-tested.
#include <algorithm>

namespace ls {

struct P2 { double x = 0, y = 0; };

struct ViewTransform2D {
    double centerZ = 0.0;        // world point shown at the viewport centre
    double centerY = 0.0;
    double pixelsPerMm = 4.0;    // zoom

    // viewportCenterPx = the pixel position of the middle of the drawing area
    P2 WorldToScreen(P2 w, P2 viewportCenterPx) const {
        return { viewportCenterPx.x + (w.x - centerZ) * pixelsPerMm,
                 viewportCenterPx.y - (w.y - centerY) * pixelsPerMm };   // minus = flip y
    }

    P2 ScreenToWorld(P2 s, P2 viewportCenterPx) const {
        return { centerZ + (s.x - viewportCenterPx.x) / pixelsPerMm,
                 centerY - (s.y - viewportCenterPx.y) / pixelsPerMm };
    }

    // Dragging the mouse right by 10 px moves the scene right, i.e. the view centre moves left.
    void PanByPixels(P2 deltaPx) {
        centerZ -= deltaPx.x / pixelsPerMm;
        centerY += deltaPx.y / pixelsPerMm;
    }

    // Zoom while keeping the world point under the cursor fixed on screen.
    void ZoomAt(P2 cursorPx, P2 viewportCenterPx, double factor) {
        const P2 before = ScreenToWorld(cursorPx, viewportCenterPx);
        pixelsPerMm = std::clamp(pixelsPerMm * factor, 0.05, 5000.0);
        const P2 after = ScreenToWorld(cursorPx, viewportCenterPx);
        centerZ += before.x - after.x;
        centerY += before.y - after.y;
    }
};

}
