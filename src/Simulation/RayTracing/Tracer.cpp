#include "Simulation/RayTracing/Tracer.h"
#include "Optics/Refraction/Refraction.h"
#include <cmath>

namespace ls {

bool IntersectSurface(const SurfaceRecord& s, const Vec3& o, const Vec3& d, double& t) {
    constexpr double kMinT = 1e-9;                 // ignore hits behind / exactly at the start
    if (IsFlatRadius(s.radius)) {
        if (std::abs(d.z()) < 1e-12) return false; // travelling parallel to the plane
        t = (s.vertexZ - o.z()) / d.z();
        return t > kMinT;
    }
    // Sphere centred on the axis at z = vertex + R.
    const double R = s.radius;
    const Vec3 centre(0.0, 0.0, s.vertexZ + R);
    const Vec3 oc = o - centre;
    const double b = oc.dot(d);
    const double c = oc.dot(oc) - R * R;
    const double disc = b * b - c;
    if (disc < 0.0) return false;
    const double root = std::sqrt(disc);
    // The surface is the hemisphere around the vertex. For R > 0 (centre ahead) that is the
    // near hit; for R < 0 (centre behind) a forward-travelling ray reaches it on the far hit.
    t = -b - (R > 0.0 ? root : -root);
    return t > kMinT;
}

TraceResult TraceRay(const std::vector<SurfaceRecord>& surfaces, const Ray& ray) {
    TraceResult out;
    Vec3 pos = ray.origin;
    Vec3 dir = ray.direction.normalized();
    out.points.push_back(pos);

    for (size_t i = 0; i < surfaces.size(); ++i) {
        const SurfaceRecord& s = surfaces[i];
        double t = 0.0;
        if (!IntersectSurface(s, pos, dir, t)) {
            out.status = RayStatus::Missed;
            out.stoppedAtSurface = static_cast<int>(i);
            out.direction = dir;
            return out;
        }
        out.opticalPathMm += s.nBefore * t;
        pos += t * dir;
        out.points.push_back(pos);

        if (std::hypot(pos.x(), pos.y()) > s.semiDiameter) {      // blocked by the rim
            out.status = RayStatus::Clipped;
            out.stoppedAtSurface = static_cast<int>(i);
            out.direction = dir;
            return out;
        }

        Vec3 normal(0.0, 0.0, -1.0);
        if (!IsFlatRadius(s.radius))
            normal = (pos - Vec3(0.0, 0.0, s.vertexZ + s.radius)).normalized();

        const RefractionResult r = Refract(dir, normal, s.nBefore, s.nAfter);
        dir = r.direction;
        if (r.total_internal_reflection) {
            out.status = RayStatus::TotalInternalReflection;
            out.stoppedAtSurface = static_cast<int>(i);
            out.direction = dir;
            return out;
        }
    }
    out.direction = dir;
    return out;
}

ParaxialResult TraceParaxial(const std::vector<SurfaceRecord>& surfaces, double z0, double y0, double u0) {
    ParaxialResult r;
    double z = z0, y = y0, u = u0;
    r.points.push_back(Vec2(z, y));
    for (const SurfaceRecord& s : surfaces) {
        y += u * (s.vertexZ - z);                       // transfer to the surface vertex
        z = s.vertexZ;
        r.points.push_back(Vec2(z, y));
        const double c = IsFlatRadius(s.radius) ? 0.0 : 1.0 / s.radius;
        u = (s.nBefore * u - y * (s.nAfter - s.nBefore) * c) / s.nAfter;   // refract
    }
    r.finalZ = z;
    r.finalHeight = y;
    r.finalSlope = u;
    return r;
}

}
