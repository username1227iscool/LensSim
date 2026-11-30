#pragma once
// The lens data model: a list of glass elements along the optical axis.
// Pure data + geometry helpers. No ImGui / OpenGL, so it is testable and saveable.
//
// Conventions (mm everywhere):
//   * +z is the optical axis, light travels left -> right.
//   * A radius is POSITIVE when its centre of curvature is on the RIGHT of the surface.
//     Biconvex = front +R, rear -R.
//   * A flat surface has radius kFlatRadius (never 0 - 1/0 would break the maths).
#include <cmath>
#include <string>
#include <vector>

namespace ls {

inline constexpr double kFlatRadius = 1e9;
inline constexpr double kDefaultGlassIndex = 1.5168;   // N-BK7 at 587.6 nm
inline bool IsFlatRadius(double R) { return std::abs(R) >= 0.999 * kFlatRadius; }

struct Element {
    std::string name = "Lens";
    double z = 0.0;                  // centre of the element on the axis
    double frontRadius = 100.0;      // surface facing the incoming light
    double rearRadius = -100.0;
    double centerThickness = 6.0;    // thickness on the axis
    double semiDiameter = 15.0;      // clear aperture radius (rays beyond this are blocked)
    double n = kDefaultGlassIndex;   // refractive index
    // Cemented (glued) to the element before it: the two share one surface and touch, with no air gap.
    // For a cemented element, z and frontRadius are DERIVED (see SortByPosition), not free.
    bool cementToPrevious = false;
};

// A thin ring that blocks rays outside `semiDiameter`. It does not bend light.
// Real lenses use one to set the f-number; it must sit in an air gap (not inside glass).
struct ApertureStop {
    bool enabled = false;
    double z = 0.0;
    double semiDiameter = 10.0;
};

struct LensDesign {
    std::vector<Element> elements;   // keep sorted front-to-back by z (SortByPosition)
    double surroundingIndex = 1.0;   // 1.0 = air
    ApertureStop stop;
};

// One refracting surface, ready for ray tracing.
struct SurfaceRecord {
    double vertexZ = 0.0;
    double radius = kFlatRadius;
    double semiDiameter = 0.0;
    double nBefore = 1.0;            // index on the light-entry side
    double nAfter = 1.0;             // index on the light-exit side
    int elementIndex = 0;            // index into the (sorted) design, -1 for the aperture stop
    bool isFront = true;
    bool isStop = false;             // aperture stop: clips rays, never refracts
};

enum class LensShape { Biconvex, PlanoConvex, Biconcave, PlanoConcave };

struct Issue {
    bool error = false;              // error = physically impossible, warning = suspicious
    std::string text;
};

// Exact sag of a spherical surface: how far it sits from its vertex plane at height y.
double Sag(double radius, double y);
// Aperture radius actually usable (a sphere can't be taller than its own radius).
double EffectiveSemiDiameter(const Element& e);
// Glass thickness at the very rim. Negative = the two surfaces cross (impossible lens).
double EdgeThickness(const Element& e);
// Smallest centre thickness that leaves `minEdge` mm of glass at the rim.
double MinThicknessForEdge(const Element& e, double minEdge);
// Thick-lens effective focal length (+ converging, - diverging, +inf if afocal).
double ElementFocalLength(const Element& e, double surroundingIndex = 1.0);
const char* ShapeName(const Element& e);

// Build an element with the requested focal length (magnitude for concave shapes).
Element MakeElement(LensShape shape, double focalLength, double n = kDefaultGlassIndex,
                    double centerThickness = 6.0, double semiDiameter = 15.0);

// Orders elements front-to-back by z, keeping each cemented group together, and updates the derived
// values of cemented elements (shared front radius, touching position). Call it after any edit.
void SortByPosition(LensDesign& d);
std::vector<SurfaceRecord> BuildSurfaces(const LensDesign& d);
std::vector<Issue> Validate(const LensDesign& d);
bool HasErrors(const std::vector<Issue>& issues);
LensDesign DefaultDesign();
// Uniformly scales every length in the design by k (radii, thicknesses, positions, apertures).
// The focal length scales by k and the f-number is unchanged: a "50 mm version" of a 100 mm design.
LensDesign ScaledDesign(const LensDesign& d, double k);
// Cheap fingerprint of every number in the design; lets the UI recompute heavy analysis only when it changed.
unsigned long long DesignHash(const LensDesign& d);

}
