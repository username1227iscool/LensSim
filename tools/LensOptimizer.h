// Offline lens designer used to make some of the presets. NOT part of the Visual Studio build.
// Damped least squares (Levenberg-Marquardt) on surface curvatures and air gaps; the focal length is held
// exact by uniformly scaling the whole design after every change; rays are aimed through the aperture stop.
#pragma once
#include <Eigen/Dense>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "Optics/LensSystem/LensDesign.h"
#include "Simulation/Analysis/Analysis.h"
#include "Simulation/RayTracing/Tracer.h"

namespace lensopt {
using namespace ls;

struct ElSpec { double n; double t; bool cemented; };

struct Spec {
    std::string name;
    double efl = 50, fnum = 4, maxFieldDeg = 10;
    double mapBlend = 0.0;                      // distortion target: 0 = f*tan(theta), 1 = f*theta (fisheye equidistant)
    std::vector<ElSpec> els;                    // thickness t in design units (scaled together with everything)
    int stopAfter = 0;                          // the stop sits in the air gap after this element
    std::vector<double> curv;                   // curvatures, one per distinct surface, front to back
    std::vector<double> gaps;                   // air gaps at each non-cemented boundary; the stop gap has TWO entries
    double bfl = 40;                            // back focal distance in design units
    double minBfl = 0, maxLenRel = 1e9, minRadiusRel = 0.18;
    std::vector<double> fieldFracs{0.0, 0.7, 1.0}, fieldW{1.0, 1.0, 1.0};
    double wDist = 0.3;
    int grid = 7;
};

struct Built {
    bool ok = false;
    LensDesign design;                          // scaled to the target focal length, with a stop radius set for the f-number
    std::vector<SurfaceRecord> open;            // same surfaces with unlimited apertures
    int stopIndex = -1;
    double stopSD = 0, imageZ = 0, k = 1, efl0 = 0;
    std::vector<int> frontS, rearS;
};

inline int NumSurfaces(const Spec& s) { int n = 0; for (auto& e : s.els) n += e.cemented ? 1 : 2; return n; }
inline int NumVars(const Spec& s) { return NumSurfaces(s) + static_cast<int>(s.gaps.size()) + 1; }

inline Eigen::VectorXd InitialVars(const Spec& s) {
    Eigen::VectorXd x(NumVars(s));
    int i = 0;
    for (double c : s.curv) x[i++] = c;
    for (double g : s.gaps) x[i++] = g;
    x[i] = s.bfl;
    return x;
}

inline Built Build(const Spec& sp, const Eigen::VectorXd& x) {
    Built b;
    const int nS = NumSurfaces(sp);
    LensDesign d;
    int ci = 0, gi = nS;
    double zRearPrev = 0, stopZ = 0;
    int prevRearCurv = -1;
    for (size_t e = 0; e < sp.els.size(); ++e) {
        Element el;
        el.n = sp.els[e].n; el.centerThickness = sp.els[e].t; el.semiDiameter = 1e3;
        el.cementToPrevious = sp.els[e].cemented;
        double frontVertex;
        int frontCurv;
        if (sp.els[e].cemented) { frontVertex = zRearPrev; frontCurv = prevRearCurv; }
        else {
            if (e == 0) frontVertex = 0.0;
            else if (static_cast<int>(e) - 1 == sp.stopAfter) {
                const double gb = std::max(0.2, x[gi++]), ga = std::max(0.2, x[gi++]);
                stopZ = zRearPrev + gb; frontVertex = zRearPrev + gb + ga;
            } else frontVertex = zRearPrev + std::max(0.3, x[gi++]);
            frontCurv = ci++;
        }
        const int rearCurv = ci++;
        auto toR = [](double c) { return std::abs(c) < 1e-9 ? kFlatRadius : 1.0 / c; };
        el.frontRadius = toR(x[frontCurv]); el.rearRadius = toR(x[rearCurv]);
        el.z = frontVertex + 0.5 * el.centerThickness;
        zRearPrev = frontVertex + el.centerThickness;
        prevRearCurv = rearCurv;
        d.elements.push_back(el);
    }
    d.stop.enabled = true; d.stop.z = stopZ; d.stop.semiDiameter = 1.0;
    const double bfl = x[nS + static_cast<int>(sp.gaps.size())];
    const double imageZ0 = zRearPrev + bfl;

    // Paraxial focal length -> scale so it is exactly the target.
    auto surf0 = BuildSurfaces(d);
    const ParaxialResult p0 = TraceParaxial(surf0, surf0.front().vertexZ - 1.0, 1.0, 0.0);
    if (!(p0.finalSlope < -1e-9)) return b;
    const double efl0 = -1.0 / p0.finalSlope;
    b.k = sp.efl / efl0; b.efl0 = efl0;
    d = ScaledDesign(d, b.k);
    b.imageZ = imageZ0 * b.k;

    // Stop radius from the paraxial marginal ray at the target f-number.
    auto surf1 = BuildSurfaces(d);
    const double rEntr = sp.efl / (2.0 * sp.fnum);
    const ParaxialResult p1 = TraceParaxial(surf1, surf1.front().vertexZ - 1.0, rEntr, 0.0);
    int si = -1;
    for (size_t i = 0; i < surf1.size(); ++i) if (surf1[i].isStop) si = static_cast<int>(i);
    if (si < 0) return b;
    double stopSD = std::abs(p1.points[static_cast<size_t>(si) + 1].y());      // paraxial first guess

    // Refine so the REAL on-axis ray aimed at the stop edge enters at rEntr (matches the Analysis panel's f-number).
    {
        std::vector<SurfaceRecord> tmp = BuildSurfaces(d);
        for (auto& s : tmp) s.semiDiameter = 1e9;
        const double z0 = tmp.front().vertexZ - 20.0;
        auto entry = [&](double sv, bool& ok) {
            Vec3 o; ok = AimRay(tmp, si, Vec3(0, 0, 1), 0.0, sv, z0, o); return o.y() - rEntr;
        };
        bool ok0 = false, ok1 = false;
        double s0 = stopSD, s1 = stopSD * 1.05;
        double f0 = entry(s0, ok0), f1 = entry(s1, ok1);
        for (int i = 0; i < 12 && ok0 && ok1 && std::abs(f1) > 1e-9; ++i) {
            if (f1 == f0) break;
            const double s2 = s1 - f1 * (s1 - s0) / (f1 - f0);
            if (!(s2 > 0.0)) break;
            s0 = s1; f0 = f1; s1 = s2; bool ok2 = false; f1 = entry(s1, ok2); ok1 = ok2;
        }
        if (ok0 && ok1 && std::abs(f1) < 1e-4) stopSD = s1;
    }
    b.stopSD = stopSD;
    d.stop.semiDiameter = b.stopSD;

    b.design = d;
    b.open = BuildSurfaces(d);
    for (auto& s : b.open) s.semiDiameter = 1e9;
    b.stopIndex = si;
    b.frontS.assign(sp.els.size(), -1); b.rearS.assign(sp.els.size(), -1);
    for (size_t i = 0; i < b.open.size(); ++i) {
        const SurfaceRecord& s = b.open[i];
        if (s.isStop) continue;
        if (!s.isFront) b.rearS[static_cast<size_t>(s.elementIndex)] = static_cast<int>(i);
        else b.frontS[static_cast<size_t>(s.elementIndex)] = static_cast<int>(i);
    }
    for (size_t e = 1; e < sp.els.size(); ++e) if (sp.els[e].cemented) b.frontS[e] = b.rearS[e - 1];
    b.ok = true;
    return b;
}

inline std::vector<std::pair<double, double>> PupilPoints(int grid) {
    std::vector<std::pair<double, double>> p;
    for (int i = 0; i < grid; ++i) for (int j = 0; j < grid; ++j) {
        const double a = -1.0 + 2.0 * i / (grid - 1), c = -1.0 + 2.0 * j / (grid - 1);
        if (a * a + c * c <= 1.0001) p.push_back({a, c});
    }
    return p;
}

inline int ResidualCount(const Spec& sp) {
    const int pts = static_cast<int>(PupilPoints(sp.grid).size());
    return static_cast<int>(sp.fieldFracs.size()) * (2 * pts + 1) + static_cast<int>(sp.els.size()) * 2 + 2 + NumSurfaces(sp);
}

inline Eigen::VectorXd Residuals(const Spec& sp, const Eigen::VectorXd& x, Built* keep = nullptr) {
    const int n = ResidualCount(sp);
    Eigen::VectorXd r = Eigen::VectorXd::Constant(n, 5.0);
    Built b = Build(sp, x);
    if (!b.ok) return r;
    constexpr double kPi = 3.14159265358979323846;
    const auto pupil = PupilPoints(sp.grid);
    const double startZ = b.open.front().vertexZ - 20.0;
    const double fail = 2.0;
    std::vector<double> maxH(b.open.size(), 0.0);
    int idx = 0;
    for (size_t f = 0; f < sp.fieldFracs.size(); ++f) {
        const double th = sp.fieldFracs[f] * sp.maxFieldDeg * kPi / 180.0;
        const Vec3 dir(0.0, std::sin(th), std::cos(th));
        std::vector<double> xs, ys; std::vector<int> okIdx;
        std::vector<std::pair<double, double>> got(pupil.size());
        std::vector<char> good(pupil.size(), 0);
        for (size_t p = 0; p < pupil.size(); ++p) {
            Vec3 o;
            if (!AimRay(b.open, b.stopIndex, dir, pupil[p].first * b.stopSD, pupil[p].second * b.stopSD, startZ, o)) continue;
            Ray ray; ray.origin = o; ray.direction = dir;
            const TraceResult tr = TraceRay(b.open, ray);
            if (tr.status != RayStatus::Ok || tr.direction.z() <= 1e-9) continue;
            for (size_t q = 1; q < tr.points.size(); ++q)
                maxH[q - 1] = std::max(maxH[q - 1], std::hypot(tr.points[q].x(), tr.points[q].y()));
            const Vec3& pe = tr.points.back();
            const double t = (b.imageZ - pe.z()) / tr.direction.z();
            got[p] = {pe.x() + t * tr.direction.x(), pe.y() + t * tr.direction.y()};
            good[p] = 1;
        }
        double mx = 0, my = 0; int cnt = 0;
        for (size_t p = 0; p < pupil.size(); ++p) if (good[p]) { mx += got[p].first; my += got[p].second; ++cnt; }
        if (cnt) { mx /= cnt; my /= cnt; }
        const double w = sp.fieldW[f];
        for (size_t p = 0; p < pupil.size(); ++p) {
            r[idx++] = good[p] ? w * (got[p].first - mx) : fail;
            r[idx++] = good[p] ? w * (got[p].second - my) : fail;
        }
        // distortion: chief ray height on the paraxial image plane vs the target mapping
        double dres = 0.0;
        if (th > 1e-9) {
            const ParaxialResult par = TraceParaxial(b.open, startZ, 1.0, 0.0);
            const double zp = par.finalZ - par.finalHeight / par.finalSlope;
            Vec3 o;
            if (AimRay(b.open, b.stopIndex, dir, 0.0, 0.0, startZ, o)) {
                Ray ray; ray.origin = o; ray.direction = dir;
                const TraceResult tr = TraceRay(b.open, ray);
                if (tr.direction.z() > 1e-9) {
                    const Vec3& pe = tr.points.back();
                    const double yc = pe.y() + (zp - pe.z()) * tr.direction.y() / tr.direction.z();
                    const double target = sp.efl * ((1.0 - sp.mapBlend) * std::tan(th) + sp.mapBlend * th);
                    dres = sp.wDist * (yc - target);
                } else dres = fail;
            } else dres = fail;
        }
        r[idx++] = dres;
    }
    // --- manufacturability penalties (mm) ---
    const double kW = 20.0, minEdge = std::max(0.8, 0.012 * sp.efl), minGap = std::max(0.4, 0.006 * sp.efl);
    const LensDesign& d = b.design;
    auto sagOf = [](double R, double h) { return Sag(R, std::min(h, 0.999 * std::abs(R))); };
    for (size_t e = 0; e < d.elements.size(); ++e) {
        const Element& el = d.elements[e];
        const double h = 1.08 * std::max(maxH[static_cast<size_t>(b.frontS[e])], maxH[static_cast<size_t>(b.rearS[e])]) + 0.3;
        double pen = 0;
        for (double R : {el.frontRadius, el.rearRadius}) if (!IsFlatRadius(R) && h > 0.97 * std::abs(R)) pen += h - 0.97 * std::abs(R);
        const double edge = el.centerThickness + sagOf(el.rearRadius, h) - sagOf(el.frontRadius, h);
        r[idx++] = kW * std::max(0.0, minEdge - edge) + kW * pen;
        // gap to the next element
        double gp = 0;
        if (e + 1 < d.elements.size() && !d.elements[e + 1].cementToPrevious) {
            const Element& nx = d.elements[e + 1];
            const double hg = 1.08 * std::max(maxH[static_cast<size_t>(b.rearS[e])], maxH[static_cast<size_t>(b.frontS[e + 1])]) + 0.3;
            const double rearOfA = el.z + 0.5 * el.centerThickness + sagOf(el.rearRadius, hg);
            const double frontOfB = nx.z - 0.5 * nx.centerThickness + sagOf(nx.frontRadius, hg);
            gp = std::max(0.0, minGap - (frontOfB - rearOfA));
        }
        r[idx++] = kW * gp;
    }
    const double lastZ = d.elements.back().z + 0.5 * d.elements.back().centerThickness;
    r[idx++] = kW * std::max(0.0, sp.minBfl - (b.imageZ - lastZ));
    r[idx++] = kW * std::max(0.0, ((b.imageZ - 0.0) - sp.maxLenRel * sp.efl));
    int counted = 0;
    for (size_t e = 0; e < d.elements.size(); ++e) {
        for (int side = 0; side < 2; ++side) {
            if (side == 0 && d.elements[e].cementToPrevious) continue;
            const double R = side == 0 ? d.elements[e].frontRadius : d.elements[e].rearRadius;
            double pen = 0;
            if (!IsFlatRadius(R) && std::abs(R) < sp.minRadiusRel * sp.efl) pen = (sp.minRadiusRel * sp.efl - std::abs(R)) / sp.efl * 10.0;
            if (counted < NumSurfaces(sp)) r[idx++] = kW * pen;
            ++counted;
        }
    }
    while (idx < n) r[idx++] = 0.0;
    if (keep) *keep = b;
    return r;
}

inline double Cost(const Eigen::VectorXd& r) { return 0.5 * r.squaredNorm(); }

inline Eigen::VectorXd Optimize(const Spec& sp, Eigen::VectorXd x, int maxIter, bool verbose) {
    double lambda = 1e-3;
    Eigen::VectorXd r = Residuals(sp, x);
    double cost = Cost(r);
    if (verbose) std::printf("  start cost %.5f\n", cost);
    for (int it = 0; it < maxIter; ++it) {
        const int m = static_cast<int>(r.size()), n = static_cast<int>(x.size());
        Eigen::MatrixXd J(m, n);
        for (int j = 0; j < n; ++j) {
            const double h = 1e-6 + 2e-4 * std::abs(x[j]);
            Eigen::VectorXd xp = x; xp[j] += h;
            J.col(j) = (Residuals(sp, xp) - r) / h;
        }
        const Eigen::MatrixXd A = J.transpose() * J;
        const Eigen::VectorXd g = J.transpose() * r;
        bool improved = false;
        for (int tries = 0; tries < 12; ++tries) {
            Eigen::MatrixXd Ad = A;
            for (int j = 0; j < n; ++j) Ad(j, j) += lambda * (A(j, j) + 1e-9);
            const Eigen::VectorXd step = Ad.partialPivLu().solve(-g);
            if (!step.allFinite()) { lambda *= 8; continue; }
            const Eigen::VectorXd xn = x + step;
            const Eigen::VectorXd rn = Residuals(sp, xn);
            const double cn = Cost(rn);
            if (cn < cost) { x = xn; r = rn; improved = (cost - cn) > 1e-9 * cost; cost = cn; lambda = std::max(1e-9, lambda / 3); break; }
            lambda *= 4;
        }
        if (verbose && it % 25 == 0) std::printf("  iter %3d cost %.6f lambda %.1e\n", it, cost, lambda);
        if (!improved && lambda > 1e6) break;
        if (!improved && it > 20 && lambda > 1e3) break;
    }
    if (verbose) std::printf("  final cost %.6f\n", cost);
    return x;
}

// Final design: apertures sized from the rays that must pass, then returned as an ordinary LensDesign.
inline LensDesign Finish(const Spec& sp, const Eigen::VectorXd& x, double margin = 1.06) {
    Built b = Build(sp, x);
    LensDesign d = b.design;
    constexpr double kPi = 3.14159265358979323846;
    const auto pupil = PupilPoints(11);
    std::vector<double> maxH(b.open.size(), 0.0);
    const double startZ = b.open.front().vertexZ - 20.0;
    for (double frac : {0.0, 0.35, 0.7, 1.0}) {
        const double th = frac * sp.maxFieldDeg * kPi / 180.0;
        const Vec3 dir(0.0, std::sin(th), std::cos(th));
        for (const auto& p : pupil) {
            Vec3 o;
            if (!AimRay(b.open, b.stopIndex, dir, p.first * b.stopSD, p.second * b.stopSD, startZ, o)) continue;
            Ray ray; ray.origin = o; ray.direction = dir;
            const TraceResult tr = TraceRay(b.open, ray);
            for (size_t q = 1; q < tr.points.size(); ++q)
                maxH[q - 1] = std::max(maxH[q - 1], std::hypot(tr.points[q].x(), tr.points[q].y()));
        }
    }
    for (size_t e = 0; e < d.elements.size(); ++e) {
        const double h = std::max(maxH[static_cast<size_t>(b.frontS[e])], maxH[static_cast<size_t>(b.rearS[e])]);
        d.elements[e].semiDiameter = margin * h + 0.3;
    }
    return d;
}

}
