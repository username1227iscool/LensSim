#include "TestFramework.h"
#include "Optics/LensSystem/LensDesign.h"
#include "Simulation/RayTracing/Tracer.h"

using namespace ls;

TEST(SagMatchesSphereGeometry) {
    // R = 50, y = 20: sag = R - sqrt(R^2 - y^2)
    CHECK_NEAR(Sag(50.0, 20.0), 50.0 - std::sqrt(2500.0 - 400.0), 1e-12);
    CHECK_NEAR(Sag(-50.0, 20.0), -(50.0 - std::sqrt(2500.0 - 400.0)), 1e-12);
    CHECK_NEAR(Sag(kFlatRadius, 20.0), 0.0, 0.0);
}

TEST(EdgeThicknessOfBiconvexIsLessThanCentre) {
    Element e = MakeElement(LensShape::Biconvex, 100.0);
    CHECK(EdgeThickness(e) < e.centerThickness);
    CHECK(EdgeThickness(e) > 0.5);                      // MakeElement leaves glass at the rim
    Element c = MakeElement(LensShape::Biconcave, 100.0);
    CHECK(EdgeThickness(c) > c.centerThickness);        // concave: edge is thicker than the centre
}

TEST(MakeElementHitsRequestedFocalLength) {
    const LensShape shapes[] = {LensShape::Biconvex, LensShape::PlanoConvex, LensShape::Biconcave, LensShape::PlanoConcave};
    for (LensShape s : shapes) {
        for (double f : {40.0, 100.0, 250.0}) {
            Element e = MakeElement(s, f);
            const double got = ElementFocalLength(e);
            const bool concave = (s == LensShape::Biconcave || s == LensShape::PlanoConcave);
            CHECK_NEAR(got, concave ? -f : f, 1e-6);
            CHECK(EdgeThickness(e) > 0.0);               // never produces a crossing lens
        }
    }
}

TEST(ThickLensFocalLengthMatchesParaxialTrace) {
    // Two independent routes to the same number: the closed-form thick-lens formula and a
    // paraxial ray trace through the real surfaces.
    LensDesign d;
    d.elements.push_back(MakeElement(LensShape::Biconvex, 80.0, 1.6, 9.0, 18.0));
    const auto surfaces = BuildSurfaces(d);
    const ParaxialResult px = TraceParaxial(surfaces, surfaces.front().vertexZ - 1.0, 1.0, 0.0);
    CHECK_NEAR(-1.0 / px.finalSlope, ElementFocalLength(d.elements[0]), 1e-9);
}

TEST(SurfacesHaveCorrectGlassOnEachSide) {
    LensDesign d = DefaultDesign();
    const auto s = BuildSurfaces(d);
    CHECK(s.size() == 2);
    CHECK_NEAR(s[0].nBefore, 1.0, 0.0); CHECK_NEAR(s[0].nAfter, d.elements[0].n, 0.0);
    CHECK_NEAR(s[1].nBefore, d.elements[0].n, 0.0); CHECK_NEAR(s[1].nAfter, 1.0, 0.0);
    CHECK_NEAR(s[1].vertexZ - s[0].vertexZ, d.elements[0].centerThickness, 1e-12);
}

TEST(ValidateFlagsBadLenses) {
    LensDesign d = DefaultDesign();
    CHECK(!HasErrors(Validate(d)));

    LensDesign thin = d;
    thin.elements[0].centerThickness = 1.0;              // too thin: rim surfaces cross
    CHECK(HasErrors(Validate(thin)));

    LensDesign overlap;
    overlap.elements.push_back(MakeElement(LensShape::Biconvex, 100.0));
    overlap.elements.push_back(MakeElement(LensShape::Biconvex, 100.0));
    overlap.elements[1].z = 3.0;                         // second lens inside the first
    CHECK(HasErrors(Validate(overlap)));
    overlap.elements[1].z = 60.0;
    CHECK(!HasErrors(Validate(overlap)));

    LensDesign bad = d;
    bad.elements[0].n = 0.5;
    CHECK(HasErrors(Validate(bad)));
}

TEST(SortByPositionOrdersFrontToBack) {
    LensDesign d;
    Element a; a.z = 50; a.name = "back";
    Element b; b.z = -10; b.name = "front";
    d.elements = {a, b};
    SortByPosition(d);
    CHECK(d.elements[0].name == "front");
}

TEST(ScalingADesignScalesTheFocalLengthAndKeepsTheFNumber) {
    LensDesign d = DefaultDesign();
    d.stop.enabled = true; d.stop.z = -8.0; d.stop.semiDiameter = 10.0;
    const LensDesign half = ScaledDesign(d, 0.5);
    const auto s1 = BuildSurfaces(d), s2 = BuildSurfaces(half);
    const auto p1 = TraceParaxial(s1, s1.front().vertexZ - 1.0, 1.0, 0.0);
    const auto p2 = TraceParaxial(s2, s2.front().vertexZ - 0.5, 1.0, 0.0);   // EFL = -y0 / slope, with y0 = 1 mm
    CHECK_NEAR(-1.0 / p2.finalSlope, 0.5 * (-1.0 / p1.finalSlope), 1e-9);
    CHECK(!HasErrors(Validate(half)));
    CHECK_NEAR(half.stop.semiDiameter, 5.0, 1e-12);
}
