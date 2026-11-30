#include "TestFramework.h"
#include "Simulation/Analysis/Analysis.h"
#include "Simulation/RayTracing/Tracer.h"
#include <cmath>

using namespace ls;

static LensDesign TwoLensesWithStop() {
    LensDesign d;
    Element a = MakeElement(LensShape::Biconvex, 100.0); a.z = 0.0;
    Element b = MakeElement(LensShape::Biconvex, 100.0); b.z = 40.0;
    d.elements = {a, b};
    d.stop.enabled = true; d.stop.z = 20.0; d.stop.semiDiameter = 8.0;      // between the lenses
    return d;
}

TEST(AimedRayHitsExactlyTheRequestedPointOnTheStop) {
    const LensDesign d = TwoLensesWithStop();
    auto s = BuildSurfaces(d);
    for (auto& x : s) x.semiDiameter = 1e9;
    int stopIndex = -1; for (size_t i = 0; i < s.size(); ++i) if (s[i].isStop) stopIndex = static_cast<int>(i);
    CHECK(stopIndex == 2);                                                   // after the first lens's two surfaces
    for (double deg : {0.0, 10.0, 25.0}) {
        const double th = deg * 3.14159265358979 / 180.0;
        const Vec3 dir(0.0, std::sin(th), std::cos(th));
        for (auto tgt : {std::pair<double, double>{0.0, 0.0}, {2.0, 1.5}, {-3.0, 5.0}}) {
            Vec3 o;
            CHECK(AimRay(s, stopIndex, dir, tgt.first, tgt.second, -30.0, o));
            Ray r; r.origin = o; r.direction = dir;
            const TraceResult tr = TraceRay(s, r);
            const Vec3& hit = tr.points[static_cast<size_t>(stopIndex) + 1];
            CHECK_NEAR(hit.x(), tgt.first, 1e-8);
            CHECK_NEAR(hit.y(), tgt.second, 1e-8);
        }
    }
}

TEST(AimingWithoutAStopIsExactAtTheFirstVertexPlane) {
    const LensDesign d = DefaultDesign();
    const auto s = BuildSurfaces(d);
    const Vec3 dir(0.0, std::sin(0.3), std::cos(0.3));
    Vec3 o;
    CHECK(AimRay(s, -1, dir, 0.0, 0.0, -50.0, o));
    const double t = (s.front().vertexZ - o.z()) / dir.z();
    CHECK_NEAR(o.y() + t * dir.y(), 0.0, 1e-12);
}

TEST(OnAxisFieldBlurMatchesTheThroughFocusAnalysis) {
    const LensDesign d = DefaultDesign();
    const AnalysisResult a = AnalyzeCollimatedBeam(d, AnalysisSettings{});
    FieldSettings cfg; cfg.maxFieldDeg = 10.0; cfg.fieldCount = 3; cfg.pupilGrid = 21;
    const FieldResult f = AnalyzeField(d, cfg);
    CHECK(f.valid);
    CHECK_NEAR(f.rmsRadius[0], a.bestRms, 0.12 * a.bestRms);                // two different samplings of the same blur
    CHECK_NEAR(f.imageHeight[0], 0.0, 1e-9);                                // chief ray on the axis
}

TEST(SmallFieldsFollowTheRectilinearMapping) {
    FieldSettings cfg; cfg.maxFieldDeg = 5.0; cfg.fieldCount = 6;
    const FieldResult f = AnalyzeField(DefaultDesign(), cfg);
    CHECK(f.valid);
    CHECK_NEAR(f.efl, 100.0, 1e-6);
    CHECK_NEAR(f.imageHeight.back() / f.rectilinear.back(), 1.0, 0.01);     // within 1 % of f*tan(theta)
    CHECK(std::abs(f.distortionPct.back()) < 1.0);
}

TEST(ReferenceMappingsAreTheStandardFormulas) {
    FieldSettings cfg; cfg.maxFieldDeg = 45.0; cfg.fieldCount = 2; cfg.pupilGrid = 3;
    const FieldResult f = AnalyzeField(DefaultDesign(), cfg);
    const double th = 45.0 * 3.14159265358979323846 / 180.0, F = f.efl;
    CHECK_NEAR(f.rectilinear.back(), F * std::tan(th), 1e-9);
    CHECK_NEAR(f.equidistant.back(), F * th, 1e-9);
    CHECK_NEAR(f.equisolid.back(), 2 * F * std::sin(th / 2), 1e-9);
    CHECK_NEAR(f.stereographic.back(), 2 * F * std::tan(th / 2), 1e-9);
}

TEST(OffAxisBeamsLoseLightToRimsAndBlurGrows) {
    const LensDesign d = TwoLensesWithStop();
    FieldSettings cfg; cfg.maxFieldDeg = 25.0; cfg.fieldCount = 6; cfg.pupilGrid = 9;
    const FieldResult f = AnalyzeField(d, cfg);
    CHECK(f.valid);
    CHECK(f.vignettedPct.front() < 1.0);                                     // on axis nothing is lost
    CHECK(f.vignettedPct.back() > f.vignettedPct.front());                  // at the field edge the rims cut the beam
    CHECK(f.rmsRadius.back() > f.rmsRadius.front());                         // and the blur grows toward the corner
}

TEST(DivergingSystemsReportNoField) {
    LensDesign d; d.elements.push_back(MakeElement(LensShape::Biconcave, 100.0));
    CHECK(!AnalyzeField(d, FieldSettings{}).valid);
}

TEST(InterpretationNamesTheRightPatterns) {
    const AnalysisResult single = AnalyzeCollimatedBeam(DefaultDesign(), AnalysisSettings{});
    const auto lines = Interpret(single);
    CHECK(lines.size() >= 3);
    CHECK(lines[0].find("in front of") != std::string::npos);                // positive singlet: undercorrected
    CHECK(lines[0].find("undercorrected") != std::string::npos);
    bool mentionsDiffraction = false;
    for (const auto& l : lines) mentionsDiffraction |= l.find("perfect lens") != std::string::npos;
    CHECK(mentionsDiffraction);
    CHECK(Interpret(AnalyzeCollimatedBeam(LensDesign{}, AnalysisSettings{})).empty());
}

TEST(DesignHashChangesWithAnyNumber) {
    LensDesign a = DefaultDesign(), b = DefaultDesign();
    CHECK(DesignHash(a) == DesignHash(b));
    b.elements[0].n += 1e-9;
    CHECK(DesignHash(a) != DesignHash(b));
    b = DefaultDesign(); b.stop.enabled = true;
    CHECK(DesignHash(a) != DesignHash(b));
}
