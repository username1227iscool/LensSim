#include "TestFramework.h"
#include "Optics/LensSystem/LensDesign.h"
#include "Simulation/Analysis/Analysis.h"
#include "Simulation/RayTracing/Tracer.h"

using namespace ls;

static LensDesign Doublet() {
    LensDesign d;
    Element crown; crown.name = "crown"; crown.z = 3.0; crown.frontRadius = 60.0; crown.rearRadius = -45.0;
    crown.centerThickness = 6.0; crown.n = 1.5168; crown.semiDiameter = 15.0;
    Element flint; flint.name = "flint"; flint.z = 999.0; flint.frontRadius = 12345.0; flint.rearRadius = -150.0;
    flint.centerThickness = 3.0; flint.n = 1.62; flint.semiDiameter = 15.0; flint.cementToPrevious = true;
    d.elements = {crown, flint};
    SortByPosition(d);                                    // derives the flint's position and front radius
    return d;
}

TEST(CementedElementsShareASurfaceAndTouch) {
    const LensDesign d = Doublet();
    CHECK_NEAR(d.elements[1].frontRadius, -45.0, 0.0);                         // shared with the crown's rear
    CHECK_NEAR(d.elements[1].z, 3.0 + 0.5 * (6.0 + 3.0), 1e-12);               // flush against it
    const auto s = BuildSurfaces(d);
    CHECK(s.size() == 3);                                                       // front, glued interface, rear
    CHECK_NEAR(s[1].nBefore, 1.5168, 0.0); CHECK_NEAR(s[1].nAfter, 1.62, 0.0);  // glass-to-glass
    CHECK_NEAR(s[2].nBefore, 1.62, 0.0);   CHECK_NEAR(s[2].nAfter, 1.0, 0.0);
    CHECK(!HasErrors(Validate(d)));                                             // touching is not "overlap"
}

TEST(CementedDoubletMatchesAnIndependentPythonTrace) {
    // Expected numbers come from a separate Python tracer (angles + trig, no shared code).
    const LensDesign d = Doublet();
    const AnalysisResult a = AnalyzeCollimatedBeam(d, AnalysisSettings{});
    CHECK_NEAR(a.efl, 96.696200737, 1e-6);
    CHECK_NEAR(a.bfl, 92.255898304, 1e-6);

    Ray r; r.origin = Vec3(0, 10.0, 0.0); r.direction = Vec3(0, 0, 1);
    const TraceResult t = TraceRay(BuildSurfaces(d), r);
    CHECK(t.status == RayStatus::Ok);
    CHECK_NEAR(t.points.back().y(), 9.617142906, 1e-8);
    CHECK_NEAR(t.points.back().z(), 8.691384396, 1e-8);
    CHECK_NEAR(t.direction.y() / t.direction.z(), -0.104379767, 1e-8);
}

TEST(SortingKeepsCementedGroupsTogether) {
    LensDesign d = Doublet();
    Element lone = MakeElement(LensShape::Biconvex, 100.0); lone.name = "lone"; lone.z = -50.0;
    d.elements.push_back(lone);
    SortByPosition(d);
    CHECK(d.elements[0].name == "lone");
    CHECK(d.elements[1].name == "crown");
    CHECK(d.elements[2].name == "flint");
    CHECK(d.elements[2].cementToPrevious);
    d.elements[1].z = 200.0;                               // drag the crown far back: its flint must follow
    SortByPosition(d);
    CHECK(d.elements[1].name == "crown" && d.elements[2].name == "flint");
    CHECK_NEAR(d.elements[2].z, 200.0 + 4.5, 1e-12);
}

TEST(FirstElementCanNeverBeCemented) {
    LensDesign d; Element e = MakeElement(LensShape::Biconvex, 100.0); e.cementToPrevious = true;
    d.elements.push_back(e);
    SortByPosition(d);
    CHECK(!d.elements[0].cementToPrevious);
    CHECK(BuildSurfaces(d).size() == 2);
}

TEST(ApertureStopSetsPupilAndFNumber) {
    LensDesign d = DefaultDesign();
    d.stop.enabled = true; d.stop.z = -10.0; d.stop.semiDiameter = 7.5;
    CHECK(!HasErrors(Validate(d)));
    const auto s = BuildSurfaces(d);
    CHECK(s.size() == 3 && s.front().isStop);                                   // stop sorted in front of the lens
    const AnalysisResult a = AnalyzeCollimatedBeam(d, AnalysisSettings{});
    CHECK_NEAR(a.pupilRadius, 7.5, 1e-6);
    CHECK_NEAR(a.fNumber, 100.0 / 15.0, 1e-5);
    CHECK(a.limitedBy == "aperture stop");
    // Stopping down cuts spherical aberration: edge-ray error scales ~ h^2.
    const AnalysisResult open = AnalyzeCollimatedBeam(DefaultDesign(), AnalysisSettings{});
    CHECK(std::abs(a.marginalLsa) < 0.35 * std::abs(open.marginalLsa));
}

TEST(ApertureStopBlocksButNeverBendsRays) {
    LensDesign with = DefaultDesign(), without = DefaultDesign();
    with.stop.enabled = true; with.stop.z = -10.0; with.stop.semiDiameter = 7.5;
    Ray r; r.origin = Vec3(0, 5.0, -20.0); r.direction = Vec3(0, std::sin(0.05), std::cos(0.05));
    const TraceResult a = TraceRay(BuildSurfaces(with), r), b = TraceRay(BuildSurfaces(without), r);
    CHECK(a.status == RayStatus::Ok);
    CHECK_NEAR(a.direction.y(), b.direction.y(), 1e-12);                        // identical bending
    CHECK_NEAR(a.points.back().y(), b.points.back().y(), 1e-12);
    Ray high = r; high.origin = Vec3(0, 9.0, -20.0);                            // outside the stop
    const TraceResult c = TraceRay(BuildSurfaces(with), high);
    CHECK(c.status == RayStatus::Clipped);
    CHECK(BuildSurfaces(with)[c.stoppedAtSurface].isStop);
}

TEST(ApertureStopInsideGlassIsAnError) {
    LensDesign d = DefaultDesign();
    d.stop.enabled = true; d.stop.z = 0.0; d.stop.semiDiameter = 5.0;           // inside the lens
    CHECK(HasErrors(Validate(d)));
    d.stop.z = 30.0;                                                            // behind the lens, in air
    CHECK(!HasErrors(Validate(d)));
}

TEST(StopBehindTheLastLensDoesNotChangeBackFocalLength) {
    LensDesign plain = DefaultDesign(), withStop = DefaultDesign();
    withStop.stop.enabled = true; withStop.stop.z = 30.0; withStop.stop.semiDiameter = 14.0;   // behind the lens
    const AnalysisResult a = AnalyzeCollimatedBeam(plain, AnalysisSettings{});
    const AnalysisResult b = AnalyzeCollimatedBeam(withStop, AnalysisSettings{});
    CHECK_NEAR(b.bfl, a.bfl, 1e-9);                      // measured from the glass, not from the stop
    CHECK_NEAR(b.paraxialFocusZ, a.paraxialFocusZ, 1e-9);
    CHECK(b.planeZ.front() > 3.0);                       // through-focus scan still starts behind the lens
}
