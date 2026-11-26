#pragma once
#include "Core/Math/Types.h"

namespace ls {
struct Ray {
    Vec3   origin    = Vec3::Zero();
    Vec3   direction = Vec3(0, 0, 1);   // unit vector
    double wavelengthNm = 550.0;
    double intensity    = 1.0;
    bool   alive        = true;         // false once clipped / lost to TIR
};
}
