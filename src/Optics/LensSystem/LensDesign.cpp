#include "Optics/LensSystem/LensDesign.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <limits>

namespace ls {
namespace {

double Curvature(double R) { return IsFlatRadius(R) ? 0.0 : 1.0 / R; }

std::string Fmt(const char* fmt, ...) {
    char buf[256];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, args);
    va_end(args);
    return buf;
}

}

double Sag(double R, double y) {
    if (IsFlatRadius(R)) return 0.0;
    const double c = 1.0 / R;
    const double s = 1.0 - c * c * y * y;
    // z = c y^2 / (1 + sqrt(1 - c^2 y^2)): stable for huge radii, exact for a sphere
    return c * y * y / (1.0 + std::sqrt(std::max(s, 0.0)));
}

double EffectiveSemiDiameter(const Element& e) {
    double h = e.semiDiameter;
    if (!IsFlatRadius(e.frontRadius)) h = std::min(h, 0.999 * std::abs(e.frontRadius));
    if (!IsFlatRadius(e.rearRadius))  h = std::min(h, 0.999 * std::abs(e.rearRadius));
    return h;
}

double EdgeThickness(const Element& e) {
    const double h = EffectiveSemiDiameter(e);
    return e.centerThickness + Sag(e.rearRadius, h) - Sag(e.frontRadius, h);
}

double MinThicknessForEdge(const Element& e, double minEdge) {
    const double h = EffectiveSemiDiameter(e);
    double need = 0.0;
    constexpr int kSamples = 64;
    for (int i = 0; i <= kSamples; ++i) {
        const double y = h * i / kSamples;
        need = std::max(need, Sag(e.frontRadius, y) - Sag(e.rearRadius, y));
    }
    return need + minEdge;
}

double ElementFocalLength(const Element& e, double n0) {
    // Surface powers, then combine across the glass thickness (thick-lens formula).
    const double p1 = (e.n - n0) * Curvature(e.frontRadius);
    const double p2 = (n0 - e.n) * Curvature(e.rearRadius);
    const double power = p1 + p2 - (e.centerThickness / e.n) * p1 * p2;
    if (std::abs(power) < 1e-12) return std::numeric_limits<double>::infinity();
    return n0 / power;
}

const char* ShapeName(const Element& e) {
    const bool ff = IsFlatRadius(e.frontRadius), rf = IsFlatRadius(e.rearRadius);
    if (ff && rf) return "flat plate";
    const bool frontConvex = e.frontRadius > 0.0;   // centre of curvature on the right
    const bool rearConvex  = e.rearRadius < 0.0;    // centre of curvature on the left
    if (ff) return rearConvex ? "plano-convex" : "plano-concave";
    if (rf) return frontConvex ? "plano-convex" : "plano-concave";
    if (frontConvex && rearConvex) return "biconvex";
    if (!frontConvex && !rearConvex) return "biconcave";
    return "meniscus";
}

Element MakeElement(LensShape shape, double f, double n, double thickness, double semiDiameter) {
    Element e;
    e.n = n;
    e.centerThickness = thickness;
    e.semiDiameter = semiDiameter;
    f = std::abs(f);
    const double k = n - 1.0;

    // First guess from the thin-lens maker's equation.
    double r1 = 0.0, r2 = 0.0;
    switch (shape) {
        case LensShape::Biconvex:     r1 =  2.0 * k * f; r2 = -r1;          e.name = "Biconvex";      break;
        case LensShape::PlanoConvex:  r1 =        k * f; r2 = kFlatRadius;  e.name = "Plano-convex";  break;
        case LensShape::Biconcave:    r1 = -2.0 * k * f; r2 = -r1;          e.name = "Biconcave";     break;
        case LensShape::PlanoConcave: r1 =       -k * f; r2 = kFlatRadius;  e.name = "Plano-concave"; break;
    }

    auto withScale = [&](double s) {
        Element t = e;
        t.frontRadius = IsFlatRadius(r1) ? r1 : r1 * s;
        t.rearRadius  = IsFlatRadius(r2) ? r2 : r2 * s;
        return t;
    };
    auto focalMagnitude = [&](double s) { return std::abs(ElementFocalLength(withScale(s))); };

    // Thickness shifts the focal length a little, and the rim needs enough glass.
    // Re-solve the radii until both are satisfied.
    for (int pass = 0; pass < 8; ++pass) {
        double lo = 0.5, hi = 2.0, s = 1.0;
        if (focalMagnitude(lo) < f && focalMagnitude(hi) > f) {
            for (int it = 0; it < 60; ++it) {
                s = 0.5 * (lo + hi);
                (focalMagnitude(s) < f ? lo : hi) = s;
            }
            s = 0.5 * (lo + hi);
        }
        e = withScale(s);                       // keeps e's current thickness
        const double smallest = std::min(IsFlatRadius(e.frontRadius) ? 1e300 : std::abs(e.frontRadius),
                                         IsFlatRadius(e.rearRadius)  ? 1e300 : std::abs(e.rearRadius));
        e.semiDiameter = std::min(semiDiameter, 0.8 * smallest);
        const double need = MinThicknessForEdge(e, 0.8);
        if (e.centerThickness >= need) break;
        e.centerThickness = need;
        r1 = e.frontRadius;                     // restart the solve from the current radii
        r2 = e.rearRadius;
    }
    return e;
}

void SortByPosition(LensDesign& d) {
    // A cemented element belongs to the group of the element in front of it; groups move as one block.
    std::vector<std::vector<Element>> groups;
    for (Element e : d.elements) {
        if (e.cementToPrevious && !groups.empty()) {
            groups.back().push_back(e);
        } else {
            e.cementToPrevious = false;                  // the first element of a group is never cemented
            groups.push_back({e});
        }
    }
    std::stable_sort(groups.begin(), groups.end(),
                     [](const std::vector<Element>& a, const std::vector<Element>& b) { return a.front().z < b.front().z; });
    d.elements.clear();
    for (std::vector<Element>& g : groups) {
        for (size_t i = 1; i < g.size(); ++i) {
            g[i].frontRadius = g[i - 1].rearRadius;      // one shared surface
            g[i].z = g[i - 1].z + 0.5 * (g[i - 1].centerThickness + g[i].centerThickness);   // touching
        }
        for (const Element& e : g) d.elements.push_back(e);
    }
}

std::vector<SurfaceRecord> BuildSurfaces(const LensDesign& design) {
    LensDesign d = design;
    SortByPosition(d);
    std::vector<SurfaceRecord> out;
    out.reserve(d.elements.size() * 2 + 1);
    for (size_t i = 0; i < d.elements.size(); ++i) {
        const Element& e = d.elements[i];
        const double sd = EffectiveSemiDiameter(e);
        if (e.cementToPrevious && !out.empty()) {
            // The glued surface already exists (the previous element's rear): glass now continues behind it.
            SurfaceRecord& shared = out.back();
            shared.nAfter = e.n;
            shared.semiDiameter = std::min(shared.semiDiameter, sd);
        } else {
            SurfaceRecord front;
            front.vertexZ = e.z - 0.5 * e.centerThickness;
            front.radius = e.frontRadius;
            front.semiDiameter = sd;
            front.nBefore = d.surroundingIndex;
            front.nAfter = e.n;
            front.elementIndex = static_cast<int>(i);
            front.isFront = true;
            out.push_back(front);
        }
        SurfaceRecord rear;
        rear.vertexZ = e.z + 0.5 * e.centerThickness;
        rear.radius = e.rearRadius;
        rear.semiDiameter = sd;
        rear.nBefore = e.n;
        rear.nAfter = d.surroundingIndex;
        rear.elementIndex = static_cast<int>(i);
        rear.isFront = false;
        out.push_back(rear);
    }

    if (d.stop.enabled) {
        SurfaceRecord stop;
        stop.vertexZ = d.stop.z;
        stop.radius = kFlatRadius;
        stop.semiDiameter = d.stop.semiDiameter;
        stop.elementIndex = -1;
        stop.isStop = true;
        auto at = std::find_if(out.begin(), out.end(), [&](const SurfaceRecord& s) { return s.vertexZ > stop.vertexZ; });
        // The stop takes whatever medium the ray is in at that point, so it never bends light.
        stop.nBefore = stop.nAfter = (at == out.begin()) ? d.surroundingIndex : (at - 1)->nAfter;
        out.insert(at, stop);
    }
    return out;
}

bool HasErrors(const std::vector<Issue>& issues) {
    return std::any_of(issues.begin(), issues.end(), [](const Issue& i) { return i.error; });
}

std::vector<Issue> Validate(const LensDesign& design) {
    std::vector<Issue> out;
    auto error = [&](std::string t) { out.push_back({true, std::move(t)}); };
    auto warn  = [&](std::string t) { out.push_back({false, std::move(t)}); };

    LensDesign d = design;
    SortByPosition(d);

    for (size_t i = 0; i < d.elements.size(); ++i) {
        const Element& e = d.elements[i];
        const int id = static_cast<int>(i) + 1;
        if (e.n < 1.0) error(Fmt("Lens %d: refractive index must be at least 1 (got %.4f).", id, e.n));
        if (e.centerThickness <= 0.0) error(Fmt("Lens %d: thickness must be positive.", id));
        if (e.semiDiameter <= 0.0) error(Fmt("Lens %d: semi-diameter must be positive.", id));
        if (std::abs(e.frontRadius) < 1e-6 || std::abs(e.rearRadius) < 1e-6)
            error(Fmt("Lens %d: a radius of 0 is not allowed (use Flat).", id));
        if (e.semiDiameter > EffectiveSemiDiameter(e) + 1e-9)
            warn(Fmt("Lens %d: semi-diameter %.1f mm is larger than a surface radius, aperture limited to %.1f mm.",
                     id, e.semiDiameter, EffectiveSemiDiameter(e)));
        if (e.centerThickness > 0.0 && std::abs(e.frontRadius) > 1e-6 && std::abs(e.rearRadius) > 1e-6) {
            const double edge = EdgeThickness(e);
            if (edge < 0.0)
                error(Fmt("Lens %d: front and rear surfaces cross at the rim (edge thickness %.2f mm). Increase the thickness.", id, edge));
            else if (edge < 0.3)
                warn(Fmt("Lens %d: very thin rim (%.2f mm).", id, edge));
        }
    }

    for (size_t i = 0; i + 1 < d.elements.size(); ++i) {
        const Element& a = d.elements[i];
        const Element& b = d.elements[i + 1];
        if (b.cementToPrevious) continue;                 // glued together on purpose
        const double h = std::min(EffectiveSemiDiameter(a), EffectiveSemiDiameter(b));
        double minGap = 1e300;
        constexpr int kSamples = 24;
        for (int s = 0; s <= kSamples; ++s) {
            const double y = h * s / kSamples;
            const double rearOfA  = a.z + 0.5 * a.centerThickness + Sag(a.rearRadius, y);
            const double frontOfB = b.z - 0.5 * b.centerThickness + Sag(b.frontRadius, y);
            minGap = std::min(minGap, frontOfB - rearOfA);
        }
        if (minGap <= 0.0)
            error(Fmt("Lenses %d and %d overlap (gap %.2f mm). Move them apart.", static_cast<int>(i) + 1,
                      static_cast<int>(i) + 2, minGap));
    }

    if (d.stop.enabled) {
        if (d.stop.semiDiameter <= 0.0) error("Aperture stop: semi-diameter must be positive.");
        for (size_t i = 0; i < d.elements.size(); ++i) {
            const Element& e = d.elements[i];
            if (d.stop.z > e.z - 0.5 * e.centerThickness && d.stop.z < e.z + 0.5 * e.centerThickness)
                error(Fmt("Aperture stop is inside the glass of lens %d. Move it into an air gap.", static_cast<int>(i) + 1));
        }
    }
    return out;
}

LensDesign ScaledDesign(const LensDesign& d, double k) {
    LensDesign out = d;
    for (Element& e : out.elements) {
        e.z *= k;
        if (!IsFlatRadius(e.frontRadius)) e.frontRadius *= k;
        if (!IsFlatRadius(e.rearRadius)) e.rearRadius *= k;
        e.centerThickness *= k;
        e.semiDiameter *= k;
    }
    out.stop.z *= k;
    out.stop.semiDiameter *= k;
    return out;
}

unsigned long long DesignHash(const LensDesign& d) {
    unsigned long long h = 1469598103934665603ull;             // FNV-1a
    auto mix = [&](const void* p, size_t n) {
        const unsigned char* b = static_cast<const unsigned char*>(p);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    };
    auto mixD = [&](double v) { mix(&v, sizeof v); };
    mixD(d.surroundingIndex);
    mixD(d.stop.enabled ? 1.0 : 0.0); mixD(d.stop.z); mixD(d.stop.semiDiameter);
    for (const Element& e : d.elements) {
        mixD(e.z); mixD(e.frontRadius); mixD(e.rearRadius); mixD(e.centerThickness);
        mixD(e.semiDiameter); mixD(e.n); mixD(e.cementToPrevious ? 1.0 : 0.0);
    }
    return h;
}

LensDesign DefaultDesign() {
    LensDesign d;
    Element e = MakeElement(LensShape::Biconvex, 100.0);
    e.name = "Biconvex f=100";
    d.elements.push_back(e);
    return d;
}

}
