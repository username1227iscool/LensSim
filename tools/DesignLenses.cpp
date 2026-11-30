// Offline designer for some of the presets. Build (not part of the Visual Studio solution):
//   g++ -std=c++17 -O2 -Isrc -I. -I<eigen> tools/DesignLenses.cpp src/Optics/Refraction/Refraction.cpp \
//       src/Optics/LensSystem/LensDesign.cpp src/Simulation/RayTracing/Tracer.cpp src/Simulation/Analysis/Analysis.cpp \
//       src/Core/IO/LensFile.cpp -I<json> -o design
// These are educational designs made with this program's own optimiser: monochromatic (one refractive index per
// glass), spherical surfaces only. They are NOT manufacturer prescriptions.
#include <cstdio>
#include <filesystem>
#include <map>
#include <random>
#include "Core/IO/LensFile.h"
#include "tools/LensOptimizer.h"
using namespace lensopt;

static std::vector<double> Scale(std::vector<double> v, double k) { for (double& x : v) x *= k; return v; }

struct Job { Spec spec; std::vector<std::string> names; std::string file; int iters = 220; std::vector<double> stages; };

static void Report(const Job& j, const Eigen::VectorXd& x, bool save) {
    const Spec& s = j.spec;
    LensDesign d = Finish(s, x);
    for (size_t i = 0; i < d.elements.size() && i < j.names.size(); ++i) d.elements[i].name = j.names[i];
    Built b = Build(s, x);
    const auto issues = Validate(d);
    const AnalysisResult on = AnalyzeCollimatedBeam(d, AnalysisSettings{});
    FieldSettings fc; fc.maxFieldDeg = s.maxFieldDeg; fc.fieldCount = 5; fc.pupilGrid = 13;
    const FieldResult f = AnalyzeFieldAt(d, b.imageZ, s.efl, fc);
    const double lastZ = d.elements.back().z + 0.5 * d.elements.back().centerThickness;
    const double len = lastZ - (d.elements.front().z - 0.5 * d.elements.front().centerThickness);
    std::printf("== %s\n   EFL %.2f  real f/%.2f  BFL %.1f  glass length %.1f  (BFL/EFL %.2f)  elements %zu  validate errors %d\n",
                s.name.c_str(), s.efl, on.fNumber, b.imageZ - lastZ, len, (b.imageZ - lastZ) / s.efl, d.elements.size(), HasErrors(issues) ? 1 : 0);
    std::printf("   pupil limited by: %s\n", on.limitedBy.c_str());
    std::printf("   field deg :"); for (double v : f.fieldDeg) std::printf(" %7.1f", v); std::printf("\n");
    std::printf("   RMS um    :"); for (double v : f.rmsRadius) std::printf(" %7.1f", v * 1000); std::printf("\n");
    std::printf("   dist %%    :"); for (double v : f.distortionPct) std::printf(" %7.2f", v); std::printf("\n");
    std::printf("   vignet %% :"); for (double v : f.vignettedPct) std::printf(" %7.1f", v); std::printf("\n");
    for (const Issue& i : issues) std::printf("   %s %s\n", i.error ? "ERROR" : "warning", i.text.c_str());
    if (save) {
        std::string err;
        if (!SaveLensFile(d, std::filesystem::path("assets/presets") / j.file, err)) std::printf("   SAVE FAILED %s\n", err.c_str());
    }
}

static Job Telephoto() {
    Job j; Spec& s = j.spec; s.name = "Telephoto 200 mm f/8"; s.efl = 200; s.fnum = 8; s.maxFieldDeg = 6.2;
    s.els = {{1.5168, 6, false}, {1.62, 3, true}, {1.62, 3.5, false}, {1.5168, 4, true}};
    s.stopAfter = 1;
    s.curv = {1 / 54.97, -1 / 42.70, -1 / 201.3, -1 / 90.0, 1 / 70.0, 1 / 200.0};
    s.gaps = {20, 50};                 // the stop sits in the gap between the two groups
    s.bfl = 60; s.minBfl = 30; s.maxLenRel = 0.9; s.minRadiusRel = 0.12;
    j.names = {"Front crown (+)", "Front flint (+ doublet)", "Rear flint (-)", "Rear crown (- doublet)"};
    j.file = "telephoto_200mm_f8.lens";
    return j;
}

static Job Retrofocus() {
    Job j; Spec& s = j.spec; s.name = "Retrofocus wide-angle 35 mm f/4 (APS-C field)"; s.efl = 35; s.fnum = 4; s.maxFieldDeg = 22;
    const double k = 0.324;            // Double Gauss rear group scaled down
    s.els = {{1.62, 2.5, false}, {1.62, 2.5, false},
             {1.67, 8.75 * k, false}, {1.67, 12.5 * k, false}, {1.699, 3.8 * k, true},
             {1.603, 3.8 * k, false}, {1.658, 11.5 * k, true}, {1.658, 7.0 * k, false}};
    s.stopAfter = 4;
    s.curv = {1 / 60.0, 1 / 28.0, 1 / 45.0, 1 / 22.0,
              1 / (56.20238 * k), 1 / (152.2858 * k), 1 / (37.68262 * k), 0.0, 1 / (24.2313 * k),
              1 / (-28.37731 * k), 0.0, 1 / (-37.92546 * k), 1 / (177.41176 * k), 1 / (-79.41143 * k)};
    s.gaps = {3, 12, 0.5 * k, 16.369945 * k, 13.747957 * k, 0.5 * k};
    s.bfl = 30; s.minBfl = 35; s.minRadiusRel = 0.15;
    s.fieldFracs = {0.0, 0.5, 0.75, 1.0}; s.fieldW = {1, 1, 1, 1};
    j.names = {"Front negative meniscus 1", "Front negative meniscus 2", "Gauss 1 positive meniscus", "Gauss 2a crown", "Gauss 2b flint",
               "Gauss 3a flint", "Gauss 3b crown", "Gauss 4 positive"};
    j.file = "retrofocus_wide_35mm_f4.lens";
    return j;
}

static Job Petzval() {
    Job j; Spec& s = j.spec; s.name = "Petzval portrait 85 mm f/3.5"; s.efl = 85; s.fnum = 3.5; s.maxFieldDeg = 10;
    s.els = {{1.5168, 6, false}, {1.62, 3, true}, {1.62, 3, false}, {1.5168, 5, false}};
    s.stopAfter = 1;
    s.curv = {1 / 54.97, -1 / 42.70, -1 / 201.3, -1 / 120.0, 1 / 80.0, 1 / 90.0, -1 / 150.0};
    s.gaps = {30, 20, 4};
    s.bfl = 40; s.minBfl = 15; s.minRadiusRel = 0.15;
    s.fieldFracs = {0.0, 0.7, 1.0}; s.fieldW = {1, 1, 1};
    j.names = {"Front crown (+)", "Front flint (cemented)", "Rear flint (-)", "Rear crown (+)"};
    j.file = "petzval_portrait_85mm_f4.lens";
    return j;
}

static Eigen::VectorXd OptimizeBest(const Spec& s, Eigen::VectorXd x0, int iters, int restarts, unsigned seed);

// Fisheye-style: grown from the working retrofocus design. One extra weak front meniscus is added, then the
// field is widened toward 80 degrees while the target mapping is blended from rectilinear to equidistant.
static void FisheyeFromRetro(bool save) {
    Job r = Retrofocus();
    Eigen::VectorXd xr = OptimizeBest(r.spec, InitialVars(r.spec), r.iters, 14, 5);

    Job j; Spec& s = j.spec; s = r.spec;
    s.name = "Fisheye-style 7.5 mm f/4 (designed at 35 mm scale, then scaled)";
    s.els.insert(s.els.begin(), ElSpec{1.62, 2.5, false});
    s.curv.assign(16, 0.0);                 // sizes only; the starting values are copied from the retrofocus below
    s.gaps.assign(7, 1.0);
    // variables: curvatures (14 -> 16), gaps (6 -> 7), bfl
    Eigen::VectorXd x0(NumVars(s));
    int i = 0;
    x0[i++] = 1 / 220.0; x0[i++] = 1 / 160.0;
    for (int c = 0; c < 14; ++c) x0[i++] = xr[c];
    x0[i++] = 3.0;
    for (int g = 0; g < 6; ++g) x0[i++] = xr[14 + g];
    x0[i++] = xr[20];
    s.stopAfter = r.spec.stopAfter + 1;
    s.minBfl = 12; s.minRadiusRel = 0.10; s.wDist = 1.0;
    s.fieldFracs = {0.0, 0.4, 0.7, 1.0}; s.fieldW = {1, 1, 1, 1};
    j.names = {"Front negative meniscus 0", "Front negative meniscus 1", "Front negative meniscus 2", "Gauss 1 positive meniscus", "Gauss 2a crown",
               "Gauss 2b flint", "Gauss 3a flint", "Gauss 3b crown", "Gauss 4 positive"};
    j.file = "fisheye_style_7p5mm_f4.lens";

    // Fine field steps: each step may break only a few rays, which the optimiser can then repair.
    auto allTrace = [&](const Eigen::VectorXd& v) {
        const Eigen::VectorXd r = Residuals(s, v);
        for (int q = 0; q < r.size(); ++q) if (r[q] == 2.0 || r[q] == 5.0) return false;
        return true;
    };
    Eigen::VectorXd x = x0, lastGood = x0;
    double lastGoodField = 0.0, lastGoodBlend = 0.0;
    for (double field = 32.0; field <= 80.0 + 1e-9; field += 2.0) {
        s.maxFieldDeg = field;
        s.mapBlend = std::min(1.0, (field - 30.0) / 30.0);          // rectilinear -> equidistant over 30..60 degrees
        x = OptimizeBest(s, x, 120, 2, 9);
        const bool ok = allTrace(x);
        std::printf("   field %4.0f deg  blend %.2f  cost %9.4f  all rays trace: %s\n", field, s.mapBlend, Cost(Residuals(s, x)), ok ? "yes" : "NO");
        if (!ok) break;
        lastGood = x; lastGoodField = field; lastGoodBlend = s.mapBlend;
    }
    x = lastGood;
    s.maxFieldDeg = lastGoodField; s.mapBlend = lastGoodBlend;
    std::printf("   widest field reached with every ray tracing: %.0f deg (full angle %.0f deg)\n", lastGoodField, 2 * lastGoodField);
    Report(j, x, false);
    // scale to the stated 7.5 mm focal length and save (uniform scaling keeps f-number and image mapping)
    LensDesign d = Finish(s, x);
    for (size_t e = 0; e < d.elements.size() && e < j.names.size(); ++e) d.elements[e].name = j.names[e];
    LensDesign small = ScaledDesign(d, 7.5 / s.efl);
    std::printf("   scaled copy: validate errors %d\n", HasErrors(Validate(small)) ? 1 : 0);
    if (save) { std::string err; SaveLensFile(small, std::filesystem::path("assets/presets") / j.file, err); }
}

static Eigen::VectorXd OptimizeBest(const Spec& s, Eigen::VectorXd x0, int iters, int restarts, unsigned seed) {
    Eigen::VectorXd x = Optimize(s, x0, iters, false);
    double bc = Cost(Residuals(s, x));
    Eigen::VectorXd best = x;
    std::mt19937 rng(seed); std::normal_distribution<double> nd(0, 1);
    for (int r = 0; r < restarts; ++r) {
        Eigen::VectorXd xp = best;
        for (int i = 0; i < xp.size(); ++i) xp[i] += (std::abs(best[i]) > 1e-6 ? 0.10 * best[i] : 0.002) * nd(rng);
        xp = Optimize(s, xp, iters, false);
        const double c = Cost(Residuals(s, xp));
        if (c < bc) { bc = c; best = xp; }
    }
    return best;
}

int main(int argc, char** argv) {
    std::map<std::string, Job (*)()> jobs{{"tele", Telephoto}, {"retro", Retrofocus}, {"petzval", Petzval}};
    const bool save = argc > 2 && std::string(argv[2]) == "save";
    if (argc > 1 && std::string(argv[1]) == "fisheye") FisheyeFromRetro(false);   // experiment only: did not converge, not shipped
    for (auto& [name, make] : jobs) {
        if (argc > 1 && std::string(argv[1]) != "all" && std::string(argv[1]) != name) continue;
        if (argc > 1 && std::string(argv[1]) == "fisheye") continue;
        Job j = make();
        Eigen::VectorXd x0 = InitialVars(j.spec);
        std::printf("---- %s: start\n", name.c_str());
        Report(j, x0, false);
        Eigen::VectorXd x = x0;
        if (!j.stages.empty()) {                       // continuation: widen the field in steps as the lens improves
            const double finalField = j.spec.maxFieldDeg;
            for (double f : j.stages) {
                j.spec.maxFieldDeg = f;
                x = OptimizeBest(j.spec, x, j.iters, 4, 5);
                std::printf("   stage to %.0f deg done, cost %.4f\n", f, Cost(Residuals(j.spec, x)));
            }
            j.spec.maxFieldDeg = finalField;
        } else {
            x = OptimizeBest(j.spec, x0, j.iters, 14, 5);
        }
        std::printf("---- %s: optimised\n", name.c_str());
        Report(j, x, save);
    }
}
