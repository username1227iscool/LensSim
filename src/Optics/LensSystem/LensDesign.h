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
};

struct LensDesign {
    std::vector<Element> elements;   // keep sorted front-to-back by z (SortByPosition)
    double surroundingIndex = 1.0;   // 1.0 = air
};

// One refracting surface, ready for ray tracing.
struct SurfaceRecord {
    double vertexZ = 0.0;
    double radius = kFlatRadius;
    double semiDiameter = 0.0;
    double nBefore = 1.0;            // index on the light-entry side
    double nAfter = 1.0;             // index on the light-exit side
    int elementIndex = 0;
    bool isFront = true;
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

void SortByPosition(LensDesign& d);
std::vector<SurfaceRecord> BuildSurfaces(const LensDesign& d);
std::vector<Issue> Validate(const LensDesign& d);
bool HasErrors(const std::vector<Issue>& issues);
LensDesign DefaultDesign();

}
