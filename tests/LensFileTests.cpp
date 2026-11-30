#include "TestFramework.h"
#include "Core/IO/LensFile.h"
#include <cstdio>
#include <filesystem>
#include <fstream>

using namespace ls;
namespace fs = std::filesystem;

static LensDesign Sample() {
    LensDesign d;
    d.elements.push_back(MakeElement(LensShape::Biconvex, 100.0));
    Element e = MakeElement(LensShape::PlanoConcave, 150.0);
    e.z = 50.0; e.name = "Weak negative";
    d.elements.push_back(e);
    return d;
}

TEST(JsonRoundTripIsExact) {
    const LensDesign d = Sample();
    LensDesign back; std::string err;
    CHECK(LensFromJson(LensToJson(d), back, err));
    CHECK(back.elements.size() == 2);
    for (size_t i = 0; i < 2; ++i) {
        CHECK(back.elements[i].name == d.elements[i].name);
        CHECK(back.elements[i].z == d.elements[i].z);                       // bit-exact doubles
        CHECK(back.elements[i].frontRadius == d.elements[i].frontRadius);
        CHECK(back.elements[i].rearRadius == d.elements[i].rearRadius);
        CHECK(back.elements[i].centerThickness == d.elements[i].centerThickness);
        CHECK(back.elements[i].semiDiameter == d.elements[i].semiDiameter);
        CHECK(back.elements[i].n == d.elements[i].n);
    }
    CHECK(IsFlatRadius(back.elements[1].rearRadius));                      // flat survives
}

TEST(SaveAndLoadThroughAFile) {
    const fs::path dir = fs::temp_directory_path() / "lenssim_test_files";
    fs::remove_all(dir);
    const fs::path path = dir / "sub" / "test.lens";                        // folder is created for us
    std::string err;
    CHECK(SaveLensFile(Sample(), path, err));
    CHECK(fs::exists(path));
    CHECK(!fs::exists(path.string() + ".tmp"));                             // temp file cleaned up
    LensDesign back;
    CHECK(LoadLensFile(path, back, err));
    CHECK(back.elements.size() == 2);
    CHECK(SaveLensFile(Sample(), path, err));                               // overwrite works too
    fs::remove_all(dir);
}

TEST(LoadRejectsBadFilesWithClearMessages) {
    LensDesign d = Sample(); std::string err;
    CHECK(!LensFromJson("this is not json", d, err));  CHECK(err.find("JSON") != std::string::npos);
    CHECK(!LensFromJson("{\"format\":\"Other\",\"version\":1,\"elements\":[]}", d, err));
    CHECK(!LensFromJson("{\"format\":\"LensSimulator\",\"version\":99,\"elements\":[]}", d, err));
    CHECK(err.find("version 99") != std::string::npos);
    CHECK(!LensFromJson("{\"format\":\"LensSimulator\",\"version\":1}", d, err));
    CHECK(!LensFromJson("{\"format\":\"LensSimulator\",\"version\":1,\"elements\":[{\"z\":0}]}", d, err));
    CHECK(err.find("front_radius") != std::string::npos);
    CHECK(d.elements.size() == 2);                                          // failed loads leave the design alone
    CHECK(!LoadLensFile("definitely/not/here.lens", d, err));
}

TEST(LoadRejectsPhysicallyInvalidValues) {
    std::string base = LensToJson(Sample()), err; LensDesign d;
    auto bad = [&](const char* from, const char* to) {
        std::string t = base; auto p = t.find(from); t.replace(p, std::string(from).size(), to);
        return LensFromJson(t, d, err);
    };
    CHECK(!bad("\"n\": 1.5168", "\"n\": 0.5"));
    CHECK(!bad("\"center_thickness\": 6.0", "\"center_thickness\": -1"));
}

TEST(LoadedElementsAreSortedByPosition) {
    LensDesign d; d.elements.push_back(MakeElement(LensShape::Biconvex, 100.0)); d.elements.push_back(d.elements[0]);
    d.elements[0].z = 80.0; d.elements[0].name = "far"; d.elements[1].z = 0.0; d.elements[1].name = "near";
    LensDesign back; std::string err;
    CHECK(LensFromJson(LensToJson(d), back, err));
    CHECK(back.elements[0].name == "near");
}

TEST(Version1FilesStillLoad) {
    // A file exactly as the previous version of the program wrote it (no stop, no cemented flag).
    const char* v1 = R"({"format":"LensSimulator","version":1,"surrounding_index":1.0,"elements":[
        {"name":"old","z":0.0,"front_radius":100.0,"rear_radius":-100.0,"center_thickness":6.0,"semi_diameter":15.0,"n":1.5168}]})";
    LensDesign d; std::string err;
    CHECK(LensFromJson(v1, d, err));
    CHECK(d.elements.size() == 1);
    CHECK(!d.stop.enabled);
    CHECK(!d.elements[0].cementToPrevious);
}

TEST(Version2RoundTripKeepsStopAndCementing) {
    LensDesign d;
    Element a = MakeElement(LensShape::Biconvex, 100.0);
    Element b = MakeElement(LensShape::Biconcave, 200.0); b.cementToPrevious = true;
    d.elements = {a, b};
    d.stop.enabled = true; d.stop.z = -7.5; d.stop.semiDiameter = 9.25;
    SortByPosition(d);
    LensDesign back; std::string err;
    CHECK(LensFromJson(LensToJson(d), back, err));
    CHECK(back.elements.size() == 2);
    CHECK(back.elements[1].cementToPrevious);
    CHECK(back.elements[1].z == d.elements[1].z);
    CHECK(back.stop.enabled); CHECK(back.stop.z == -7.5); CHECK(back.stop.semiDiameter == 9.25);
}

TEST(NewerFileVersionsAreRejected) {
    LensDesign d; std::string err;
    CHECK(!LensFromJson("{\"format\":\"LensSimulator\",\"version\":3,\"elements\":[]}", d, err));
    CHECK(err.find("version 3") != std::string::npos);
    CHECK(!LensFromJson("{\"format\":\"LensSimulator\",\"version\":2,\"stop\":{\"enabled\":true},\"elements\":[]}", d, err));
}
