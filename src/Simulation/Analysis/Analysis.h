#pragma once
// Optical analysis of a LensDesign for a collimated beam on the axis (object at infinity):
// focal lengths, spherical aberration, and how sharp the focus is.
// No ImGui: it returns numbers and curves, the UI plots them.
#include "Optics/LensSystem/LensDesign.h"
#include <string>
#include <vector>

namespace ls {

struct AnalysisSettings {
    int rayCount = 41;               // rays across the aperture
    double apertureFraction = 1.0;   // how much of the full entrance pupil the test beam fills (stop down < 1)
    int planeSamples = 241;          // points on the through-focus curve
};

struct AnalysisResult {
    bool valid = false;              // numbers below are meaningful
    bool converging = false;         // forms a real focus
    std::string message;             // why something is missing / a hint

    // Paraxial (small-angle) numbers
    double efl = 0.0;                // effective focal length
    double bfl = 0.0;                // back focal length (last surface -> paraxial focus)
    double paraxialFocusZ = 0.0;
    double pupilRadius = 0.0;        // largest on-axis ray that gets through every rim and the stop
    std::string limitedBy;           // what sets that limit ("aperture stop", "rim of lens 2", ...)
    double entranceRadius = 0.0;     // radius of the beam actually used = apertureFraction * pupilRadius
    double fNumber = 0.0;            // efl / (2 * entranceRadius)

    // Ray fan: one entry per ray that made it through (ordered by height)
    std::vector<double> rayHeight;   // where the ray entered (mm from the axis)
    std::vector<double> crossingZ;   // where it crosses the optical axis
    std::vector<double> lsa;         // longitudinal spherical aberration = crossingZ - paraxialFocusZ
    std::vector<double> tsa;         // transverse aberration: ray height at the paraxial focus plane
    int raysTraced = 0;
    int raysPassed = 0;              // the rest were blocked by a rim (vignetted)
    double marginalLsa = 0.0;        // for the outermost ray
    double marginalTsa = 0.0;

    // Through-focus: RMS spot radius on a plane moved along the axis
    std::vector<double> planeZ;
    std::vector<double> rmsRadius;
    double bestFocusZ = 0.0;         // plane with the smallest RMS spot ("circle of least confusion")
    double bestRms = 0.0;
    double paraxialRms = 0.0;
};

AnalysisResult AnalyzeCollimatedBeam(const LensDesign& design, const AnalysisSettings& settings);

// Plain-English reading of the numbers above ("edge rays focus 3.6 mm short: undercorrected ...").
std::vector<std::string> Interpret(const AnalysisResult& r);

// ---- Off-axis (field) analysis ----------------------------------------------------------------------
// Beams arriving at an angle theta from the axis. Each beam is aimed through the middle of the aperture
// stop (or the first lens), then the spot on the image plane is measured. The image plane sits at the
// best on-axis focus, like a real camera focused on a distant object.
struct FieldSettings {
    double maxFieldDeg = 20.0;       // half-angle of the largest field
    int fieldCount = 21;             // angles from 0 to maxFieldDeg
    int pupilGrid = 9;               // rays across the pupil (N x N grid, points outside the circle skipped)
    double apertureFraction = 1.0;
};

struct FieldResult {
    bool valid = false;
    std::string message;
    double efl = 0.0;
    double imagePlaneZ = 0.0;            // where the spot sizes are measured (best on-axis focus)
    double paraxialFocusZ = 0.0;         // where image heights / distortion are measured (standard definition)
    std::vector<double> fieldDeg;
    std::vector<double> imageHeight;     // chief ray height on the paraxial image plane
    std::vector<double> distortionPct;   // vs. an ideal rectilinear lens (f * tan theta)
    std::vector<double> rectilinear, equidistant, equisolid, stereographic;   // reference mappings (mm)
    std::vector<double> rmsRadius;       // RMS spot radius about the spot centre (mm)
    std::vector<double> vignettedPct;    // share of the beam blocked by rims / lost to reflection
};

FieldResult AnalyzeField(const LensDesign& design, const FieldSettings& settings);
// Same, but with the image plane and focal length supplied (used by the lens optimiser).
FieldResult AnalyzeFieldAt(const LensDesign& design, double imagePlaneZ, double efl, const FieldSettings& settings);

// "ray_height_mm,crossing_z_mm,lsa_mm,tsa_mm" rows, ready for a spreadsheet.
std::string AnalysisToCsv(const AnalysisResult& r);

}
