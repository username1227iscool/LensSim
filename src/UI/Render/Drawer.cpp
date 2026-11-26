#include "UI/Render/Drawer.h"
namespace ls::ui {
    // A line with a small triangle at the end showing which way the light travels.
    void DrawRayArrow(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float thickness) {
        dl->AddLine(a, b, col, thickness);

        float dx = b.x - a.x, dy = b.y - a.y;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len < 2.0f) return;
        dx /= len; dy /= len;                                   // unit direction on screen

        const float headLen = 12.0f, headHalfWidth = 5.0f;
        const ImVec2 base(b.x - dx * headLen, b.y - dy * headLen);
        // (-dy, dx) is perpendicular to (dx, dy)
        dl->AddTriangleFilled(b,
            ImVec2(base.x - dy * headHalfWidth, base.y + dx * headHalfWidth),
            ImVec2(base.x + dy * headHalfWidth, base.y - dx * headHalfWidth),
            col);
    }
}