#include "TestFramework.h"
#include "Simulation/RayTracing/Tracer.h"

using namespace ls;

static Ray MakeRay(double y, double angle, double z0) {
    Ray r;
    r.origin = Vec3(0, y, z0);
    r.direction = Vec3(0, std::sin(angle), std::cos(angle));
    return r;
}

TEST(FlatSlabShiftsRayButKeepsItsDirection) {
    // Exact result: a ray through a parallel glass plate leaves parallel to how it entered,
    // displaced sideways by  t * sin(a - a') / cos(a')   (Snell: sin a = n sin a').
    LensDesign d;
    Element e; e.frontRadius = kFlatRadius; e.rearRadius = kFlatRadius;
    e.centerThickness = 10.0; e.n = 1.5; e.semiDiameter = 50.0; e.z = 0.0;
    d.elements.push_back(e);
    const auto s = BuildSurfaces(d);

    const double a = 0.3;
    const double ap = std::asin(std::sin(a) / 1.5);
    const TraceResult r = TraceRay(s, MakeRay(0.0, a, -10.0));
    CHECK(r.status == RayStatus::Ok);
    CHECK(r.points.size() == 3);

    const double yIn  = 5.0 * std::tan(a);                 // from z=-10 to the front face at z=-5
    const double yOut = yIn + 10.0 * std::tan(ap);          // across 10 mm of glass
    CHECK_NEAR(r.points[1].y(), yIn, 1e-12);
    CHECK_NEAR(r.points[2].y(), yOut, 1e-12);
    CHECK_NEAR(r.direction.y(), std::sin(a), 1e-12);        // same direction as it entered
    CHECK_NEAR(r.direction.z(), std::cos(a), 1e-12);
    CHECK_NEAR(r.opticalPathMm, 5.0 / std::cos(a) + 1.5 * 10.0 / std::cos(ap), 1e-12);
}

TEST(SnellsLawHoldsAtASphericalSurface) {
    // One surface: air -> glass (n=1.5), R=+50. A ray parallel to the axis at height 20.
    SurfaceRecord s;
    s.vertexZ = 0; s.radius = 50.0; s.semiDiameter = 40.0; s.nBefore = 1.0; s.nAfter = 1.5;
    const TraceResult r = TraceRay({s}, MakeRay(20.0, 0.0, -10.0));
    CHECK(r.status == RayStatus::Ok);

    const double sin1 = 20.0 / 50.0;                       // angle of incidence = angle at the centre
    const double t1 = std::asin(sin1);
    const double t2 = std::asin(sin1 / 1.5);
    const double expectedSlope = -std::tan(t1 - t2);       // bends toward the axis
    CHECK_NEAR(r.direction.y() / r.direction.z(), expectedSlope, 1e-12);
    CHECK_NEAR(r.points[1].z(), 50.0 - std::sqrt(2500.0 - 400.0), 1e-12);   // hit point on the sphere
}

TEST(ConcaveSurfaceBendsTheOtherWay) {
    SurfaceRecord s;
    s.vertexZ = 0; s.radius = -50.0; s.semiDiameter = 40.0; s.nBefore = 1.0; s.nAfter = 1.5;
    const TraceResult r = TraceRay({s}, MakeRay(20.0, 0.0, -10.0));
    CHECK(r.status == RayStatus::Ok);
    CHECK(r.direction.y() > 0.0);                          // pushed away from the axis
    CHECK_NEAR(r.points[1].z(), -(50.0 - std::sqrt(2500.0 - 400.0)), 1e-12);
}

TEST(RayOutsideTheApertureIsClipped) {
    LensDesign d = DefaultDesign();                         // semi-diameter 15
    const auto s = BuildSurfaces(d);
    const TraceResult r = TraceRay(s, MakeRay(20.0, 0.0, -20.0));
    CHECK(r.status == RayStatus::Clipped);
    CHECK(r.stoppedAtSurface == 0);
    const TraceResult inside = TraceRay(s, MakeRay(10.0, 0.0, -20.0));
    CHECK(inside.status == RayStatus::Ok);
}

TEST(TotalInternalReflectionIsDetected) {
    // Glass -> air on a flat face at 60 degrees (critical angle for n=1.5 is 41.8 degrees).
    SurfaceRecord s;
    s.vertexZ = 0; s.radius = kFlatRadius; s.semiDiameter = 100.0; s.nBefore = 1.5; s.nAfter = 1.0;
    const TraceResult r = TraceRay({s}, MakeRay(0.0, 60.0 * 3.14159265358979 / 180.0, -10.0));
    CHECK(r.status == RayStatus::TotalInternalReflection);
}

TEST(RayThatNeverReachesASphereIsMissed) {
    SurfaceRecord s;
    s.vertexZ = 0; s.radius = 10.0; s.semiDiameter = 40.0; s.nBefore = 1.0; s.nAfter = 1.5;
    const TraceResult r = TraceRay({s}, MakeRay(30.0, 0.0, -10.0));    // higher than the sphere
    CHECK(r.status == RayStatus::Missed);
}

TEST(RealRayConvergesToParaxialRayForTinyHeights) {
    LensDesign d = DefaultDesign();
    const auto s = BuildSurfaces(d);
    const double h = 1e-4;
    const TraceResult real = TraceRay(s, MakeRay(h, 0.0, s.front().vertexZ - 1.0));
    const ParaxialResult par = TraceParaxial(s, s.front().vertexZ - 1.0, h, 0.0);
    CHECK(real.status == RayStatus::Ok);
    const double realSlope = real.direction.y() / real.direction.z();
    CHECK_NEAR(realSlope / par.finalSlope, 1.0, 1e-6);
}

TEST(ThickLensEflFromRealRaysMatchesFormula) {
    LensDesign d;
    d.elements.push_back(MakeElement(LensShape::Biconvex, 120.0, 1.5168, 8.0, 20.0));
    const auto s = BuildSurfaces(d);
    const double h = 1e-5;                                // tiny ray: effectively paraxial
    const TraceResult r = TraceRay(s, MakeRay(h, 0.0, s.front().vertexZ - 1.0));
    const double slope = r.direction.y() / r.direction.z();
    CHECK_NEAR(-h / slope, 120.0, 1e-3);
}
