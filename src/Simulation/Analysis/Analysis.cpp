#include "Simulation/Analysis/Analysis.h"
#include "Simulation/RayTracing/Tracer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ls {

AnalysisResult AnalyzeCollimatedBeam(const LensDesign& design, const AnalysisSettings& cfg) {
    AnalysisResult out;
    const std::vector<SurfaceRecord> surfaces = BuildSurfaces(design);
    if (surfaces.empty()) {
        out.message = "Add a lens to analyse.";
        return out;
    }

    // ---- Paraxial: focal length and focus position --------------------------------------
    const double zStart = surfaces.front().vertexZ - 1.0;
    const ParaxialResult px = TraceParaxial(surfaces, zStart, 1.0, 0.0);
    out.valid = true;
    if (std::abs(px.finalSlope) < 1e-12) {
        out.message = "No focusing power (afocal system).";
        return out;
    }
    out.efl = -1.0 / px.finalSlope;                                       // y0 = 1 mm
    out.converging = px.finalSlope < 0.0;
    out.paraxialFocusZ = px.finalZ - px.finalHeight / px.finalSlope;
    out.bfl = out.paraxialFocusZ - surfaces.back().vertexZ;
    if (!out.converging) {
        out.message = "Diverging system: no real focus. Showing paraxial numbers only.";
        return out;
    }

    const double fraction = std::clamp(cfg.apertureFraction, 0.05, 1.0);
    out.entranceRadius = fraction * surfaces.front().semiDiameter;
    out.fNumber = out.efl / (2.0 * out.entranceRadius);

    // ---- Real rays: a collimated fan across the aperture -----------------------------------
    struct Landing { double h, z, y, slope; };            // where a ray ended up after the last surface
    std::vector<Landing> landed;
    const int n = std::clamp(cfg.rayCount, 5, 2000);
    for (int i = 0; i < n; ++i) {
        const double h = out.entranceRadius * (i + 1) / n;               // skip h = 0 (no aberration)
        Ray ray;
        ray.origin = Vec3(0.0, h, zStart);
        ray.direction = Vec3(0.0, 0.0, 1.0);
        const TraceResult tr = TraceRay(surfaces, ray);
        ++out.raysTraced;
        if (tr.status != RayStatus::Ok || tr.direction.z() <= 1e-9) continue;
        ++out.raysPassed;
        const Vec3& p = tr.points.back();
        landed.push_back({h, p.z(), p.y(), tr.direction.y() / tr.direction.z()});
    }
    if (landed.empty()) {
        out.valid = false;
        out.message = "No rays made it through the lenses (all blocked).";
        return out;
    }

    double maxAbsLsa = 0.0;
    for (const Landing& l : landed) {
        const double crossing = std::abs(l.slope) > 1e-12 ? l.z - l.y / l.slope : out.paraxialFocusZ;
        out.rayHeight.push_back(l.h);
        out.crossingZ.push_back(crossing);
        out.lsa.push_back(crossing - out.paraxialFocusZ);
        out.tsa.push_back(l.y + l.slope * (out.paraxialFocusZ - l.z));
        maxAbsLsa = std::max(maxAbsLsa, std::abs(out.lsa.back()));
    }
    out.marginalLsa = out.lsa.back();
    out.marginalTsa = out.tsa.back();

    // ---- Through focus: RMS spot radius on planes around the focus ---------------------
    // A ring of rays at height h carries weight proportional to h (its area), and lands on a ring
    // of radius |y|, so the RMS spot radius is sqrt(sum(w y^2) / sum(w)).
    auto rmsAt = [&](double plane) {
        double sw = 0.0, swy2 = 0.0;
        for (const Landing& l : landed) {
            const double y = l.y + l.slope * (plane - l.z);
            sw += l.h;
            swy2 += l.h * y * y;
        }
        return std::sqrt(swy2 / sw);
    };

    const double half = std::max(1.0, 1.5 * maxAbsLsa);
    const double zMin = std::max(out.paraxialFocusZ - half, surfaces.back().vertexZ + 0.05);
    const double zMax = out.paraxialFocusZ + half;
    const int samples = std::clamp(cfg.planeSamples, 11, 2001);
    out.bestRms = 1e300;
    for (int i = 0; i < samples; ++i) {
        const double z = zMin + (zMax - zMin) * i / (samples - 1);
        const double rms = rmsAt(z);
        out.planeZ.push_back(z);
        out.rmsRadius.push_back(rms);
        if (rms < out.bestRms) { out.bestRms = rms; out.bestFocusZ = z; }
    }
    out.paraxialRms = rmsAt(out.paraxialFocusZ);
    return out;
}

std::string AnalysisToCsv(const AnalysisResult& r) {
    std::string s = "ray_height_mm,crossing_z_mm,lsa_mm,tsa_mm\n";
    char buf[160];
    for (size_t i = 0; i < r.rayHeight.size(); ++i) {
        std::snprintf(buf, sizeof buf, "%.6f,%.6f,%.6f,%.6f\n", r.rayHeight[i], r.crossingZ[i], r.lsa[i], r.tsa[i]);
        s += buf;
    }
    return s;
}

}
