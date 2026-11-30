#include "Simulation/Analysis/Analysis.h"
#include "Simulation/RayTracing/Tracer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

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
    // Last GLASS surface (an aperture stop behind the last lens must not count as the back of the lens).
    double lastGlassZ = surfaces.back().vertexZ;
    for (auto it = surfaces.rbegin(); it != surfaces.rend(); ++it)
        if (!it->isStop) { lastGlassZ = it->vertexZ; break; }
    out.bfl = out.paraxialFocusZ - lastGlassZ;
    if (!out.converging) {
        out.message = "Diverging system: no real focus. Showing paraxial numbers only.";
        return out;
    }

    // ---- Entrance pupil: the biggest on-axis ray that survives every rim and the stop -----------
    auto trace = [&](double h) {
        Ray r;
        r.origin = Vec3(0.0, h, zStart);
        r.direction = Vec3(0.0, 0.0, 1.0);
        return TraceRay(surfaces, r);
    };
    auto passes = [&](double h) {
        const TraceResult t = trace(h);
        return t.status == RayStatus::Ok && t.direction.z() > 1e-9;
    };
    LensDesign sorted = design;
    SortByPosition(sorted);
    const double hMax = surfaces.front().semiDiameter;
    double pupil = hMax;
    out.limitedBy = surfaces.front().isStop ? "aperture stop" : "rim of the first lens";
    if (!passes(1e-6)) {
        out.valid = false;
        out.message = "No rays made it through the lenses (all blocked).";
        return out;
    }
    if (!passes(hMax)) {
        double lo = 1e-6, hi = hMax;                   // lo passes, hi is blocked: bisect to the edge
        for (int i = 0; i < 60; ++i) {
            const double mid = 0.5 * (lo + hi);
            (passes(mid) ? lo : hi) = mid;
        }
        pupil = lo;
        const TraceResult blocked = trace(hi);         // who stopped the first ray that fails?
        if (blocked.status == RayStatus::TotalInternalReflection) {
            out.limitedBy = "total internal reflection";
        } else if (blocked.stoppedAtSurface >= 0) {
            const SurfaceRecord& s = surfaces[static_cast<size_t>(blocked.stoppedAtSurface)];
            if (s.isStop) out.limitedBy = "aperture stop";
            else if (s.elementIndex >= 0 && s.elementIndex < static_cast<int>(sorted.elements.size()))
                out.limitedBy = "rim of lens " + std::to_string(s.elementIndex + 1) + " (" +
                                sorted.elements[static_cast<size_t>(s.elementIndex)].name + ")";
        }
    }
    out.pupilRadius = pupil;
    const double fraction = std::clamp(cfg.apertureFraction, 0.05, 1.0);
    out.entranceRadius = fraction * pupil;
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
    const double zMin = std::max(out.paraxialFocusZ - half, lastGlassZ + 0.05);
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

// ---------------------------------------------------------------------------------------------------
std::vector<std::string> Interpret(const AnalysisResult& a) {
    std::vector<std::string> out;
    if (!a.valid) return out;
    if (!a.converging) {
        out.push_back("This system spreads light out instead of focusing it, so there is no real focus to analyse. "
                      "Add a positive lens behind it to see focusing behaviour.");
        return out;
    }
    char buf[512];

    // 1. The shape of the spherical-aberration curve.
    const size_t n = a.lsa.size();
    if (n >= 5) {
        int signChanges = 0;
        size_t peak = 0;
        for (size_t i = 0; i < n; ++i) {
            if (i > 0 && a.lsa[i] * a.lsa[i - 1] < 0.0) ++signChanges;
            if (std::abs(a.lsa[i]) > std::abs(a.lsa[peak])) peak = i;
        }
        const bool peakAtEdge = peak + 1 >= n - n / 10;
        if (signChanges == 0 && peakAtEdge) {
            const bool inFront = a.marginalLsa < 0.0;
            std::snprintf(buf, sizeof buf,
                "Spherical aberration: the outermost rays cross the axis %.2f mm %s the paraxial focus, and the error grows steadily "
                "toward the edge. This is the classic uncorrected pattern (%s).",
                std::abs(a.marginalLsa), inFront ? "in front of" : "behind",
                inFront ? "undercorrected, typical of a simple positive lens" : "overcorrected, typical of a negative lens or a design that over-compensates");
        } else if (signChanges > 0) {
            std::snprintf(buf, sizeof buf,
                "Spherical aberration: the focus error changes sign across the aperture (an S-shaped curve). Designers do this on purpose: "
                "rays from different zones of the lens are balanced against each other so the overall blur stays small. The largest error is %.2f mm.",
                std::abs(a.lsa[peak]));
        } else {
            std::snprintf(buf, sizeof buf,
                "Spherical aberration: the largest error (%.2f mm) is inside the aperture, not at its edge. That means higher-order aberration: "
                "the edge rays are being pulled back toward the others.", std::abs(a.lsa[peak]));
        }
        out.push_back(buf);
    }

    // 2. Where best focus is, and what refocusing buys.
    const double shift = a.bestFocusZ - a.paraxialFocusZ;
    if (a.bestRms > 0.0) {
        const double gain = a.paraxialRms / a.bestRms;
        if (std::abs(shift) < 0.02 * std::max(1.0, std::abs(a.marginalLsa))) {
            out.push_back("Through focus: best focus sits on the paraxial focus, so refocusing gains nothing.");
        } else {
            std::snprintf(buf, sizeof buf,
                "Through focus: the sharpest plane is %.2f mm %s the paraxial focus. Focusing there shrinks the blur from %.1f to %.1f micrometres (%.1fx smaller).",
                std::abs(shift), shift < 0.0 ? "in front of" : "behind", a.paraxialRms * 1000.0, a.bestRms * 1000.0, gain);
            out.push_back(buf);
        }
    }

    // 3. Compare with the diffraction limit.
    const double airy = 1.22 * 0.00055 * a.fNumber;                         // mm, green light
    if (airy > 0.0 && a.bestRms > 0.0) {
        const double ratio = a.bestRms / airy;
        const char* verdict = ratio < 1.5 ? "close to the diffraction limit, so more correction would barely help"
                            : ratio < 5.0 ? "moderately aberrated: visibly softer than a perfect lens at this aperture"
                                          : "strongly aberration-limited: a perfect lens at this aperture would be far sharper";
        std::snprintf(buf, sizeof buf,
            "Sharpness: best-focus RMS blur is %.1f micrometres; a perfect lens at f/%.2f blurs about %.1f micrometres (Airy radius, green light). "
            "That is %.1fx larger: %s.", a.bestRms * 1000.0, a.fNumber, airy * 1000.0, ratio, verdict);
        out.push_back(buf);
        if (ratio >= 1.5) {
            std::snprintf(buf, sizeof buf,
                "Tip: closing down one stop (beam x0.71, set Aperture used to %.2f) typically cuts this kind of blur about 2.8x.", 0.7071);
            out.push_back(buf);
        }
    }

    // 4. The edge offset.
    if (std::abs(a.marginalTsa) > 0.0) {
        std::snprintf(buf, sizeof buf,
            "Edge offset: on the paraxial focus plane the outermost ray lands %.0f micrometres from the axis (transverse aberration, third tab).",
            std::abs(a.marginalTsa) * 1000.0);
        out.push_back(buf);
    }
    return out;
}

// ---------------------------------------------------------------------------------------------------
FieldResult AnalyzeFieldAt(const LensDesign& design, double imageZ, double efl, const FieldSettings& cfg) {
    FieldResult out;
    out.efl = efl;
    out.imagePlaneZ = imageZ;
    const std::vector<SurfaceRecord> surfaces = BuildSurfaces(design);
    if (surfaces.empty()) { out.message = "Add a lens to analyse."; return out; }

    std::vector<SurfaceRecord> open = surfaces;                      // for aiming: rims must not cut the search short
    for (SurfaceRecord& s : open) s.semiDiameter = 1e9;
    int stopIndex = -1;
    for (size_t i = 0; i < surfaces.size(); ++i) if (surfaces[i].isStop) { stopIndex = static_cast<int>(i); break; }

    const double fraction = std::clamp(cfg.apertureFraction, 0.05, 1.0);
    double pupilR = 0.0;
    if (stopIndex >= 0) pupilR = surfaces[static_cast<size_t>(stopIndex)].semiDiameter;
    else pupilR = AnalyzeCollimatedBeam(design, AnalysisSettings{}).pupilRadius;
    pupilR *= fraction;
    if (!(pupilR > 0.0)) { out.message = "No usable aperture."; return out; }

    const double startZ = surfaces.front().vertexZ - 20.0;
    const ParaxialResult par = TraceParaxial(surfaces, startZ, 1.0, 0.0);
    const double paraxialZ = std::abs(par.finalSlope) > 1e-12 ? par.finalZ - par.finalHeight / par.finalSlope : imageZ;
    out.paraxialFocusZ = paraxialZ;
    const int grid = std::clamp(cfg.pupilGrid, 3, 25);
    const int count = std::clamp(cfg.fieldCount, 2, 181);
    const double maxField = std::clamp(cfg.maxFieldDeg, 0.0, 89.0);
    constexpr double kPi = 3.14159265358979323846;
    const double nan = std::numeric_limits<double>::quiet_NaN();

    for (int k = 0; k < count; ++k) {
        const double deg = maxField * k / (count - 1);
        const double th = deg * kPi / 180.0;
        const Vec3 dir(0.0, std::sin(th), std::cos(th));

        auto imagePoint = [&](const TraceResult& tr, double plane, double& x, double& y) {
            if (tr.direction.z() <= 1e-9) return false;
            const Vec3& p = tr.points.back();
            const double t = (plane - p.z()) / tr.direction.z();
            x = p.x() + t * tr.direction.x();
            y = p.y() + t * tr.direction.y();
            return true;
        };

        // Chief ray: through the middle of the pupil. Traced without rims, so it is always available as a reference.
        double chiefY = nan;
        {
            Vec3 o;
            if (AimRay(open, stopIndex, dir, 0.0, 0.0, startZ, o)) {
                Ray r; r.origin = o; r.direction = dir;
                double cx, cy;
                if (imagePoint(TraceRay(open, r), paraxialZ, cx, cy)) chiefY = cy;
            }
        }

        double sx = 0.0, sy = 0.0, sxx = 0.0;
        int passed = 0, total = 0;
        std::vector<std::pair<double, double>> pts;
        for (int i = 0; i < grid; ++i) {
            for (int j = 0; j < grid; ++j) {
                const double px = -1.0 + 2.0 * i / (grid - 1), py = -1.0 + 2.0 * j / (grid - 1);
                if (px * px + py * py > 1.0001) continue;
                ++total;
                Vec3 o;
                if (!AimRay(open, stopIndex, dir, px * pupilR, py * pupilR, startZ, o)) continue;
                Ray r; r.origin = o; r.direction = dir;
                const TraceResult tr = TraceRay(surfaces, r);       // with the real rims: blocked rays are lost
                double x, y;
                if (tr.status != RayStatus::Ok || !imagePoint(tr, imageZ, x, y)) continue;
                pts.push_back({x, y});
                sx += x; sy += y;
                ++passed;
            }
        }
        double rms = nan;
        if (passed > 0) {
            const double mx = sx / passed, my = sy / passed;
            for (const auto& p : pts) sxx += (p.first - mx) * (p.first - mx) + (p.second - my) * (p.second - my);
            rms = std::sqrt(sxx / passed);
        }

        const double rect = (deg < 89.5) ? efl * std::tan(th) : nan;
        out.fieldDeg.push_back(deg);
        out.imageHeight.push_back(chiefY);
        out.rectilinear.push_back(rect);
        out.equidistant.push_back(efl * th);
        out.equisolid.push_back(2.0 * efl * std::sin(th / 2.0));
        out.stereographic.push_back(2.0 * efl * std::tan(th / 2.0));
        out.distortionPct.push_back((k > 0 && std::isfinite(rect) && rect > 1e-12) ? (chiefY - rect) / rect * 100.0 : 0.0);
        out.rmsRadius.push_back(rms);
        out.vignettedPct.push_back(total > 0 ? 100.0 * (total - passed) / total : 100.0);
    }
    out.valid = true;
    return out;
}

FieldResult AnalyzeField(const LensDesign& design, const FieldSettings& cfg) {
    const AnalysisResult on = AnalyzeCollimatedBeam(design, AnalysisSettings{});
    FieldResult out;
    if (!on.valid || !on.converging || on.planeZ.empty()) {
        out.message = on.message.empty() ? "Needs a lens that forms a real focus." : on.message;
        return out;
    }
    return AnalyzeFieldAt(design, on.bestFocusZ, on.efl, cfg);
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
