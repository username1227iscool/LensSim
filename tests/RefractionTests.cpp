#include "TestFramework.h"
#include "Optics/Refraction/Refraction.h"
#include <numbers>

using namespace ls;

TEST(NormalIncidenceIsUnbent) {
    auto r = Refract(Vec3(0, 0, 1), Vec3(0, 0, -1), 1.0, 1.5);
    CHECK(!r.total_internal_reflection);
    CHECK_NEAR(r.direction.z(), 1.0, 1e-12);
}

TEST(SnellsLawAirToGlass) {
    const double t1 = 30.0 * std::numbers::pi / 180.0;
    Vec3 d(std::sin(t1), 0, std::cos(t1));
    auto r = Refract(d, Vec3(0, 0, -1), 1.0, 1.5);
    const double sinT2 = r.direction.x();                    // |d| = 1, normal along z
    CHECK_NEAR(1.0 * std::sin(t1), 1.5 * sinT2, 1e-12);
}

TEST(TotalInternalReflectionBeyondCriticalAngle) {
    const double t1 = 60.0 * std::numbers::pi / 180.0;       // critical angle for n=1.5 is ~41.8 deg
    Vec3 d(std::sin(t1), 0, std::cos(t1));
    auto r = Refract(d, Vec3(0, 0, -1), 1.5, 1.0);
    CHECK(r.total_internal_reflection);
    CHECK_NEAR(r.direction.z(), -std::cos(t1), 1e-12);
}
