#pragma once
#include "imgui.h"
#include <vector>
#include "Rendering/Viewports/ViewTransform2D.h"

namespace ls {
    void simulateRays(ImDrawList* dl, const ViewTransform2D& view, P2 vc,
        const std::vector<ImVec2>& starts, const std::vector<float>& angles,
        const std::vector<ImU32>& colors);
}