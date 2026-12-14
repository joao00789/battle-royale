#include "camera/OrbitCamera.h"
#include <algorithm>
#include <cmath>
#include "world/World.h"

namespace br {

void OrbitCamera::update(float dt, const World& world, const Vec3& playerPos, float deltaYaw, float deltaPitch) {
    yaw_ -= deltaYaw;  // arrastar para a direita gira a visao para a direita
    pitch_ = clampf(pitch_ + deltaPitch, 0.02f, 1.3f);
    Vec3 desired = playerPos + Vec3(0, 1.4f, 0);
    if (first_) { target_ = desired; first_ = false; }
    else target_ = target_ + (desired - target_) * (1.0f - std::exp(-14.0f * dt));
    pos_ = target_ + Vec3(std::cos(pitch_) * std::sin(yaw_), std::sin(pitch_), std::cos(pitch_) * std::cos(yaw_)) * dist_;
    float th = world.terrainHeight(pos_.x, pos_.z), lv = 0.0f;
    float minY = th + 0.6f;
    if (world.waterDistance(pos_.x, pos_.z, th, &lv) < 0.0f) minY = std::max(minY, lv + 0.5f);  // nao atravessa o chao nem a agua (mar, lagos, rios)
    if (pos_.y < minY) pos_.y = minY;
}

CameraParams OrbitCamera::params() const {
    CameraParams c;
    c.pos = pos_;
    c.forward = normalize(target_ - pos_);
    c.right = normalize(cross(c.forward, Vec3(0, 1, 0)));
    c.up = cross(c.right, c.forward);
    c.view = Mat4::lookAt(pos_, target_, Vec3(0, 1, 0));
    return c;
}

}  // namespace br
