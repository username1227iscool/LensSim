#include "TestFramework.h"
#include "Core/IO/Prescription.h"
#include "Simulation/Analysis/Analysis.h"

using namespace ls;

static const char* kCooke = R"(
# Cooke triplet
 22.01359,   3.25896, 1.62041, 8
-435.76044,  6.00755, 1.0,     8
-22.21328,   0.99997, 1.62004, 7
 20.29192,   2.375,   1.0,     7
 0,          2.37541, 1.0,     4.6, stop
 79.68360,   2.95208, 1.62041, 7.5
-18.39533,  42.20778, 1.0,     7.5
)";

static const char* kGauss = R"(
radius, thickness, index, semi_diameter
 56.20238, 8.75, 1.67, 20
152.28580, 0.5, 1.0, 20
 37.68262, 12.5, 1.67, 18
 0, 3.8, 1.699, 17
 24.23130, 16.369945, 1.0, 16
 0, 13.747957, 1.0, 11.5, stop
-28.37731, 3.8, 1.603, 15
 0, 11.5, 1.658, 15
-37.92546, 0.5, 1.0, 15
177.41176, 7.0, 1.658, 14
-79.41143, 60.0, 1.0, 14
)";

TEST(SingletTableMatchesTheThickLensFormula) {
    LensDesign d; std::string err;
    CHECK(ParsePrescription("60, 6, 1.5168, 15\n-60, 80, 1.0, 15\n", d, err));
    CHECK(d.elements.size() == 1);
    CHECK_NEAR(d.elements[0].frontRadius, 60.0, 0.0); CHECK_NEAR(d.elements[0].rearRadius, -60.0, 0.0);
    CHECK_NEAR(d.elements[0].z, 3.0, 1e-12);                                    // centre of a 6 mm element starting at z=0
    const AnalysisResult a = AnalyzeCollimatedBeam(d, AnalysisSettings{});
    CHECK_NEAR(a.efl, ElementFocalLength(d.elements[0]), 1e-9);
}

TEST(CookeTripletImportsWithCorrectFocalLength) {
    LensDesign d; std::string err;
    CHECK(ParsePrescription(kCooke, d, err));
    CHECK(d.elements.size() == 3);
    CHECK(d.stop.enabled);
    CHECK(!HasErrors(Validate(d)));
    // Independent Python trace of the same prescription: EFL 50.021324530, BFL 42.436413088.
    const AnalysisResult a = AnalyzeCollimatedBeam(d, AnalysisSettings{});
    CHECK_NEAR(a.efl, 50.021324530, 1e-6);
    CHECK_NEAR(a.bfl, 42.436413088, 1e-6);
    CHECK(a.limitedBy == "aperture stop");
    CHECK(a.fNumber > 4.0 && a.fNumber < 6.5);
    CHECK(a.bestRms < 0.01);                                                    // near-diffraction-limited on axis
}

TEST(DoubleGaussImportsCementedGroupsAndStop) {
    LensDesign d; std::string err;
    CHECK(ParsePrescription(kGauss, d, err));          // the header line is skipped automatically
    CHECK(d.elements.size() == 6);
    int cemented = 0; for (const Element& e : d.elements) cemented += e.cementToPrevious ? 1 : 0;
    CHECK(cemented == 2);                                                       // two glued doublets
    CHECK(d.stop.enabled);
    CHECK_NEAR(d.stop.z, 8.75 + 0.5 + 12.5 + 3.8 + 16.369945, 1e-9);
    CHECK(!HasErrors(Validate(d)));
    const AnalysisResult a = AnalyzeCollimatedBeam(d, AnalysisSettings{});
    CHECK_NEAR(a.efl, 92.699505483, 1e-6);                                      // independent Python trace
    CHECK_NEAR(a.bfl, 56.827936750, 1e-6);
    CHECK(a.pupilRadius > 17.0 && a.pupilRadius < 19.5);                        // f/2.5 wide open with this stop size
    // Stopped down to a 12 mm beam (about f/3.9) the independent Python trace gave 9.9 um RMS.
    AnalysisSettings cfg; cfg.apertureFraction = 12.0 / a.pupilRadius;
    const AnalysisResult slow = AnalyzeCollimatedBeam(d, cfg);
    CHECK_NEAR(slow.entranceRadius, 12.0, 1e-9);
    CHECK_NEAR(slow.bestRms, 0.0099, 0.0008);
}

TEST(FlatWordsAndZeroBothMeanFlat) {
    LensDesign d; std::string err;
    CHECK(ParsePrescription("inf, 5, 1.5, 10\nflat; 50; 1.0; 10\n", d, err));
    CHECK(IsFlatRadius(d.elements[0].frontRadius) && IsFlatRadius(d.elements[0].rearRadius));
}

TEST(BadTablesGiveHelpfulMessages) {
    LensDesign d = DefaultDesign(); std::string err;
    CHECK(!ParsePrescription("50, 5, 1.5, 10\n-50, abc, 1.0\n", d, err));       CHECK(err.find("Line 2") != std::string::npos);
    CHECK(!ParsePrescription("50, 5, 0.9, 10\n-50, 5, 1.0\n", d, err));         CHECK(err.find("index") != std::string::npos);
    CHECK(!ParsePrescription("50, 5, 1.5, 10\n", d, err));                      CHECK(err.find("last surface") != std::string::npos);
    CHECK(!ParsePrescription("50, 5, 1.0, 10\n-50, 5, 1.0\n", d, err));         CHECK(err.find("No glass") != std::string::npos);
    CHECK(!ParsePrescription("50, 5, 1.5, 10\n0, 1, 1.5, 5, stop\n-50, 5, 1.0\n", d, err));
    CHECK(err.find("stop") != std::string::npos);                               // a stop cannot sit inside glass
    CHECK(!ParsePrescription("# only a comment\n", d, err));
    CHECK(!ParsePrescription("50, 5\n", d, err));
    CHECK(d.elements.size() == 1);                                              // failed imports leave the design alone
}
