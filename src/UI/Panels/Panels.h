#pragma once
#include "Rendering/Viewports/ViewTransform2D.h"
#include "Optics/LensSystem/LensDesign.h"
#include "Simulation/Analysis/Analysis.h"
#include <filesystem>
#include <string>
#include <vector>

namespace ls::ui {

// A light source as the user typed it: where it starts and which way it points.
// How it turns into rays depends on PanelState::beamMode.
struct DisplayRay {
    float start[2] = {-60.0f, 0.0f};    // (z, y) mm
    float angleRad = 0.0f;              // radians from the +z axis, positive = up (+y)
    float color[3] = { 1.0f, 0.35f, 0.25f };
    bool  visible  = true;
};

inline std::vector<DisplayRay> DefaultRays() {
    DisplayRay a;                                                    // red: on-axis beam
    DisplayRay b; b.angleRad = -0.10f;                               // blue: beam arriving at an angle
    b.color[0] = 0.3f; b.color[1] = 0.8f; b.color[2] = 1.0f;
    return { a, b };
}

enum class BeamMode { Collimated, PointSource };
enum class FileAction { None, New, Open, OpenPath, Save, SaveAs };

struct PanelState {
    bool lensEditor   = true;
    bool properties   = true;
    bool rayViewport  = true;
    bool rayInput     = true;
    bool imagePreview = true;
    bool analysis     = true;
    bool imguiDemo    = false;

    // ---- the lens document -----------------------------------------------------------
    LensDesign design = DefaultDesign();
    int selectedLens = 0;                  // index into design.elements, -1 = none
    std::filesystem::path currentFile;     // empty = never saved
    bool dirty = false;                    // unsaved changes

    // ---- ray viewport ----------------------------------------------------------------
    ViewTransform2D view;
    std::vector<DisplayRay> rays = DefaultRays();
    int selectedRay = 0;
    BeamMode beamMode = BeamMode::Collimated;
    int raysPerSource = 15;                // odd numbers keep a ray on the centre line
    float beamFill = 1.0f;                 // fraction of the first lens aperture the beam covers
    bool showParaxial = false;             // overlay the small-angle approximation
    bool showFocusMarkers = true;

    // ---- analysis ---------------------------------------------------------------------
    AnalysisSettings analysisSettings;
    AnalysisResult analysisResult;         // refreshed every frame (cheap)
    FieldSettings fieldSettings;           // off-axis analysis (heavier: only recomputed when the design or settings change)
    FieldResult fieldResult;
    unsigned long long fieldKey = 0;       // fingerprint of what fieldResult was computed from

    // ---- file handling ----------------------------------------------------------------
    FileAction fileRequest = FileAction::None;   // set by menu / shortcuts, handled in DrawFileDialogs
    std::filesystem::path requestedPath;         // for FileAction::OpenPath
    std::string status;                          // short message shown in the menu bar
    double statusUntil = 0.0;
};

// Window titles double as dock-layout keys.
inline constexpr const char* kLensEditor   = "Lens Editor";
inline constexpr const char* kProperties   = "Properties";
inline constexpr const char* kRayViewport  = "Ray Viewport";
inline constexpr const char* kRayInput     = "Ray Input";
inline constexpr const char* kImagePreview = "Image Preview";
inline constexpr const char* kAnalysis     = "Analysis";

void DrawLensEditor(PanelState& state);    // LensEditorPanel.cpp
void DrawProperties(bool& open);
void DrawRayViewport(PanelState& state);   // RayViewportPanel.cpp
void DrawRayInput(PanelState& state);      // RayInputPanel.cpp
void DrawImagePreview(bool& open);
void DrawAnalysis(PanelState& state);      // AnalysisPanel.cpp

// FilePanel.cpp
void DrawFileDialogs(PanelState& state);   // shortcuts + Save As / Open / unsaved-changes dialogs
void SetStatus(PanelState& state, const std::string& message);
std::filesystem::path UserLensDirectory();     // <working dir>/lenses
std::filesystem::path PresetDirectory();       // <working dir>/assets/presets
std::filesystem::path PrescriptionDirectory(); // <working dir>/assets/prescriptions
std::vector<std::filesystem::path> ListFiles(const std::filesystem::path& dir, const char* extension);
std::vector<std::filesystem::path> ListLensFiles(const std::filesystem::path& dir);
std::string DisplayName(const PanelState& state);

// Menu bar + dockspace host + default layout. Call once per frame.
// Returns true if the user chose File > Exit.
bool DrawMainShell(PanelState& panels);

}
