#pragma once
// Exact ray tracing through spherical surfaces (Snell's law at every hit),
// plus the small-angle "paraxial" approximation for comparison.
// No ImGui / OpenGL: it returns data, the viewport draws it.
#include "Core/Math/Types.h"
#include "Optics/LensSystem/LensDesign.h"
#include "Optics/Rays/Ray.h"
#include <vector>

namespace ls {

enum class RayStatus {
    Ok,                       // made it through every surface
    Missed,                   // never reached a surface (line misses the sphere)
    Clipped,                  // hit the glass beyond the semi-diameter (blocked by the lens barrel)
    TotalInternalReflection   // could not leave the glass
};

struct TraceResult {
    std::vector<Vec3> points;            // start, then one point per surface reached
    Vec3 direction = Vec3(0, 0, 1);      // unit direction after the last surface it passed
    RayStatus status = RayStatus::Ok;
    int stoppedAtSurface = -1;           // index into the surface list when status != Ok
    double opticalPathMm = 0.0;          // sum of n * distance (needed later for wave optics)
};

// Distance t along the ray to the surface, or false if it never gets there.
bool IntersectSurface(const SurfaceRecord& s, const Vec3& origin, const Vec3& direction, double& t);

// Trace one ray (origin + unit direction) through all surfaces, in order.
// Positions are (x, y, z) with z along the optical axis; meridional rays have x = 0.
TraceResult TraceRay(const std::vector<SurfaceRecord>& surfaces, const Ray& ray);

// Ray aiming. Finds the start point (on the plane z = startZ) of a ray with the given direction so that it
// lands at (targetX, targetY) on surface `targetIndex` - e.g. the middle of the aperture stop. Use
// targetIndex = -1 to aim at the plane of the first surface vertex (nothing refracts before it).
// Pass surfaces with huge semi-diameters so the search is never cut short by a rim.
bool AimRay(const std::vector<SurfaceRecord>& surfaces, int targetIndex, const Vec3& direction,
            double targetX, double targetY, double startZ, Vec3& origin);

struct ParaxialResult {
    std::vector<Vec2> points;            // (z, y)
    double finalZ = 0, finalHeight = 0, finalSlope = 0;
};

// Small-angle trace: y' = y + t*u at each transfer, n'u' = n u - y (n'-n)/R at each surface.
// slope0 is dy/dz. Exact only as the ray height -> 0.
ParaxialResult TraceParaxial(const std::vector<SurfaceRecord>& surfaces, double z0, double y0, double slope0);

}
