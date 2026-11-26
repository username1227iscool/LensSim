#pragma once
#include "Core/Math/Types.h"

namespace ls {

struct RefractionResult {
    bool total_internal_reflection = false;
    Vec3 direction = Vec3::Zero();   // refracted, or reflected if TIR
};

// Vector form of Snell's law  (n1 sin t1 = n2 sin t2).
//   incident: unit direction of incoming ray
//   normal:   unit surface normal (any sign; flipped internally to oppose incident)
RefractionResult Refract(const Vec3& incident, const Vec3& normal, double n1, double n2);

// Mirror reflection about a unit normal.
Vec3 Reflect(const Vec3& incident, const Vec3& normal);

}
