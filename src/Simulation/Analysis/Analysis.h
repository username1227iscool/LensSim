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
    double apertureFraction = 1.0;   // how much of the first lens's semi-diameter the beam fills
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
    double entranceRadius = 0.0;
    double fNumber = 0.0;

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

// "ray_height_mm,crossing_z_mm,lsa_mm,tsa_mm" rows, ready for a spreadsheet.
std::string AnalysisToCsv(const AnalysisResult& r);

}
