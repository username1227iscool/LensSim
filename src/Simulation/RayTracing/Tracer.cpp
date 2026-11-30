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

        // 1e-9 mm of slack: a ray aimed exactly at the edge of an aperture must not be lost to rounding noise.
        if (std::hypot(pos.x(), pos.y()) > s.semiDiameter + 1e-9) {      // blocked by the rim
            out.status = RayStatus::Clipped;
            out.stoppedAtSurface = static_cast<int>(i);
            out.direction = dir;
            return out;
        }

        if (s.isStop) continue;                     // aperture stop: only blocks, never bends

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

bool AimRay(const std::vector<SurfaceRecord>& surfaces, int targetIndex, const Vec3& direction,
            double targetX, double targetY, double startZ, Vec3& origin) {
    const Vec3 d = direction.normalized();
    if (d.z() < 1e-9 || surfaces.empty()) return false;
    if (targetIndex < 0) {                                   // nothing bends the ray before this plane: exact
        const double t = (surfaces.front().vertexZ - startZ) / d.z();
        origin = Vec3(targetX - t * d.x(), targetY - t * d.y(), startZ);
        return true;
    }
    if (targetIndex >= static_cast<int>(surfaces.size())) return false;

    const double zt = surfaces[static_cast<size_t>(targetIndex)].vertexZ;
    auto hit = [&](const Vec2& u, Vec2& out) {
        Ray r;
        r.origin = Vec3(u.x(), u.y(), startZ);
        r.direction = d;
        const TraceResult tr = TraceRay(surfaces, r);
        if (tr.points.size() < static_cast<size_t>(targetIndex) + 2) return false;   // never reached the target surface
        const Vec3& p = tr.points[static_cast<size_t>(targetIndex) + 1];
        out = Vec2(p.x(), p.y());
        return true;
    };

    // Newton iteration on the 2-D start position, starting from the straight-line guess.
    const Vec2 target(targetX, targetY);
    Vec2 u(targetX - (zt - startZ) * d.x() / d.z(), targetY - (zt - startZ) * d.y() / d.z());
    constexpr double kStep = 1e-5;
    for (int iter = 0; iter < 40; ++iter) {
        Vec2 f;
        if (!hit(u, f)) return false;
        f -= target;
        if (f.norm() < 1e-10) { origin = Vec3(u.x(), u.y(), startZ); return true; }
        Vec2 fx, fy;
        if (!hit(u + Vec2(kStep, 0.0), fx) || !hit(u + Vec2(0.0, kStep), fy)) return false;
        Eigen::Matrix2d J;
        J.col(0) = (fx - target - f) / kStep;
        J.col(1) = (fy - target - f) / kStep;
        if (std::abs(J.determinant()) < 1e-14) return false;
        Vec2 step = J.inverse() * f;
        const double len = step.norm();
        if (len > 50.0) step *= 50.0 / len;                  // damp wild steps
        u -= step;
    }
    return false;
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
