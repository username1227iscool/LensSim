#pragma once
#include "Rendering/Viewports/ViewTransform2D.h"
#include <vector>

namespace ls::ui {

    // A ray as the user typed it: a start point in world space (z, y) in millimetres plus the
    // angle it travels at. No physics yet; the viewport just draws it.
    struct DisplayRay {
        float start[2] = { -60.0f, 0.0f };   // (z, y) mm
        float angleRad = 0.0f;              // radians from the +z axis, positive = up (+y)
        float color[3] = { 1.0f, 0.35f, 0.25f };
        bool  visible = true;
    };

    inline std::vector<DisplayRay> DefaultRays() {
        DisplayRay a; a.angleRad = 0.0f;             // red, from upper left, angled down

        return { a };
    }

    struct PanelState {
        bool lensEditor = true;
        bool properties = true;
        bool rayViewport = true;
        bool rayInput = true;
        bool imagePreview = true;
        bool analysis = true;
        bool imguiDemo = false;

        // Ray viewport state
        ViewTransform2D view;
        std::vector<DisplayRay> rays = DefaultRays();
        int selectedRay = 0;

        // Lens editor state (index into lensOrder, -1 = none)
        int selectedLens = -1;
    };

    // Window titles double as dock-layout keys.
    inline constexpr const char* kLensEditor = "Lens Editor";
    inline constexpr const char* kProperties = "Properties";
    inline constexpr const char* kRayViewport = "Ray Viewport";
    inline constexpr const char* kRayInput = "Ray Input";
    inline constexpr const char* kImagePreview = "Image Preview";
    inline constexpr const char* kAnalysis = "Analysis";

    void DrawLensEditor(PanelState& state);    // add / edit / delete lenses (LensEditorPanel.cpp)
    void DrawProperties(bool& open);
    void DrawRayViewport(PanelState& state);   // draws the rays   (RayViewportPanel.cpp)
    void DrawRayInput(PanelState& state);      // type the rays in (RayInputPanel.cpp)
    void DrawImagePreview(bool& open);
    void DrawAnalysis(bool& open);

    // Menu bar + dockspace host + default layout. Call once per frame.
    // Returns true if the user chose File > Exit.
    bool DrawMainShell(PanelState& panels);

}