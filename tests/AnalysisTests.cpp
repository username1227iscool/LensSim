#include "TestFramework.h"
#include "Simulation/Analysis/Analysis.h"
#include <algorithm>

using namespace ls;

static LensDesign Single(LensShape s, double f = 100.0, double sd = 15.0) {
    LensDesign d;
    d.elements.push_back(MakeElement(s, f, kDefaultGlassIndex, 6.0, sd));
    return d;
}

TEST(AnalysisReportsFocalLengthAndFNumber) {
    const AnalysisResult a = AnalyzeCollimatedBeam(Single(LensShape::Biconvex), AnalysisSettings{});
    CHECK(a.valid); CHECK(a.converging);
    CHECK_NEAR(a.efl, 100.0, 1e-6);
    CHECK_NEAR(a.fNumber, 100.0 / 30.0, 1e-6);            // f / (2 * 15 mm)
    CHECK(a.bfl > 90.0 && a.bfl < 100.0);                  // focus sits a bit less than f behind the rear vertex
}

TEST(ConvexLensHasUnderCorrectedSphericalAberration) {
    // Textbook result: for a simple positive lens, edge rays focus CLOSER to the lens than central rays.
    const AnalysisResult a = AnalyzeCollimatedBeam(Single(LensShape::Biconvex), AnalysisSettings{});
    CHECK(a.marginalLsa < -0.5);
    CHECK(a.marginalTsa != 0.0);
    // Best focus lies between the marginal crossing and the paraxial focus, and beats the paraxial focus.
    CHECK(a.bestFocusZ < a.paraxialFocusZ);
    CHECK(a.bestFocusZ > a.paraxialFocusZ + a.marginalLsa);
    CHECK(a.bestRms < a.paraxialRms);
}

TEST(AberrationGrowsAsHeightSquared) {
    // Third-order spherical aberration scales as h^2: doubling the ray height ~quadruples it.
    AnalysisSettings cfg; cfg.rayCount = 40; cfg.apertureFraction = 0.5;
    const AnalysisResult a = AnalyzeCollimatedBeam(Single(LensShape::Biconvex), cfg);
    CHECK(a.lsa.size() == 40);
    const double ratio = a.lsa[39] / a.lsa[19];           // h = 10 vs h = 5 mm... heights are 7.5/(40) * (i+1)
    CHECK_NEAR(ratio, 4.0, 0.25);
}

TEST(PlanoConvexOrientationMattersForSphericalAberration) {
    // Classic lens-design fact: a plano-convex lens with its CURVED side toward a distant object
    // has much less spherical aberration than with its flat side toward it.
    Element curvedFirst = MakeElement(LensShape::PlanoConvex, 100.0);
    Element flatFirst = curvedFirst;
    flatFirst.frontRadius = kFlatRadius;
    flatFirst.rearRadius = -curvedFirst.frontRadius;
    LensDesign a, b;
    a.elements.push_back(curvedFirst);
    b.elements.push_back(flatFirst);
    const AnalysisResult ra = AnalyzeCollimatedBeam(a, AnalysisSettings{});
    const AnalysisResult rb = AnalyzeCollimatedBeam(b, AnalysisSettings{});
    CHECK_NEAR(ra.efl, rb.efl, 1e-6);                      // same focal length either way round
    CHECK(std::abs(rb.marginalLsa) > 2.0 * std::abs(ra.marginalLsa));
    CHECK(rb.bestRms > ra.bestRms);
}

TEST(SmallerApertureMeansLessAberration) {
    AnalysisSettings wide, narrow; narrow.apertureFraction = 0.4;
    const AnalysisResult w = AnalyzeCollimatedBeam(Single(LensShape::Biconvex), wide);
    const AnalysisResult n = AnalyzeCollimatedBeam(Single(LensShape::Biconvex), narrow);
    CHECK(std::abs(n.marginalLsa) < std::abs(w.marginalLsa));
    CHECK(n.bestRms < w.bestRms);
}

TEST(DivergingAndEmptySystemsAreHandled) {
    LensDesign empty;
    CHECK(!AnalyzeCollimatedBeam(empty, AnalysisSettings{}).valid);
    const AnalysisResult c = AnalyzeCollimatedBeam(Single(LensShape::Biconcave), AnalysisSettings{});
    CHECK(c.valid); CHECK(!c.converging);
    CHECK_NEAR(c.efl, -100.0, 1e-6);
}

TEST(NarrowSecondLensLimitsTheEntrancePupil) {
    LensDesign d;
    d.elements.push_back(MakeElement(LensShape::Biconvex, 100.0, kDefaultGlassIndex, 6.0, 15.0));
    Element second = MakeElement(LensShape::Biconvex, 100.0, kDefaultGlassIndex, 6.0, 8.0);   // narrower
    second.z = 40.0;
    d.elements.push_back(second);
    const AnalysisResult a = AnalyzeCollimatedBeam(d, AnalysisSettings{});
    CHECK(a.valid);
    CHECK(a.pupilRadius < 15.0 && a.pupilRadius > 4.0);   // the beam is cut down to what the 2nd lens can pass
    CHECK(a.limitedBy.find("rim of lens 2") != std::string::npos);
    CHECK(a.raysPassed == a.raysTraced);                   // ... so every ray we then trace gets through
    CHECK_NEAR(a.fNumber, a.efl / (2.0 * a.pupilRadius), 1e-9);   // f-number follows from the cut-down pupil
}

TEST(CsvHasOneRowPerRay) {
    const AnalysisResult a = AnalyzeCollimatedBeam(Single(LensShape::Biconvex), AnalysisSettings{});
    const std::string csv = AnalysisToCsv(a);
    CHECK(static_cast<size_t>(std::count(csv.begin(), csv.end(), '\n')) == a.rayHeight.size() + 1);
}
