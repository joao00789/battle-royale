#pragma once
#include "math/Math.h"

namespace br {

struct CameraParams {
    Mat4 view = Mat4::identity();
    Vec3 pos, forward{0, 0, -1}, right{1, 0, 0}, up{0, 1, 0};
    float fovY = 1.0f, nearZ = 0.2f, farZ = 900.0f;
};

}  // namespace br
