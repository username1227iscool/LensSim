#include "Optics/Refraction/Refraction.h"
#include <cmath>

namespace ls {

Vec3 Reflect(const Vec3& d, const Vec3& n) {
    return d - 2.0 * d.dot(n) * n;
}

RefractionResult Refract(const Vec3& d, const Vec3& normal, double n1, double n2) {
    Vec3 n = normal;
    double cosI = -d.dot(n);
    if (cosI < 0.0) { n = -n; cosI = -cosI; }

    const double eta = n1 / n2;
    const double k = 1.0 - eta * eta * (1.0 - cosI * cosI);

    RefractionResult r;
    if (k < 0.0) {
        r.total_internal_reflection = true;
        r.direction = Reflect(d, n);
        return r;
    }
    r.direction = (eta * d + (eta * cosI - std::sqrt(k)) * n).normalized();
    return r;
}



}
