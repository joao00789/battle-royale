#include "camera/OrbitCamera.h"
#include <algorithm>
#include <cmath>
#include "world/World.h"

namespace br {

void OrbitCamera::update(float dt, const Vec3& playerPos, float deltaYaw, float deltaPitch, const World* world) {
    yaw_ -= deltaYaw;  // arrastar para a direita gira a visao para a direita
    pitch_ = clampf(pitch_ + deltaPitch, 0.02f, 1.3f);
    Vec3 desired = playerPos + Vec3(0, 1.4f, 0);
    if (first_) { target_ = desired; first_ = false; }
    else target_ = target_ + (desired - target_) * (1.0f - std::exp(-14.0f * dt));
    pos_ = target_ + Vec3(std::cos(pitch_) * std::sin(yaw_), std::sin(pitch_), std::cos(pitch_) * std::cos(yaw_)) * dist_;
    if (world) world->clipCamera(target_, pos_);  // paredes das casas nao tapam o jogador
    float minY = std::max(World::height(pos_.x, pos_.z), 0.0f) + 0.6f;  // nao atravessa o chao nem o mar
    if (pos_.y < minY) pos_.y = minY;
}

void OrbitCamera::zoomBy(float factor) {
    dist_ = clampf(dist_ * factor, 6.5f, 260.0f);
    pitch_ = lerpf(0.38f, 1.25f, smoothstepf(6.5f, 140.0f, dist_));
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
