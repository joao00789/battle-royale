#include "player/Player.h"
#include <algorithm>
#include <cmath>

namespace br {

void Player::reset(const Vec3& p) {
    spawn_ = p;
    pos = p;
    velY_ = 0.0f;
    grounded_ = true;
}

bool Player::canStand(const World&, float nx, float nz, float stepLen) const {
    float h = World::height(nx, nz);
    if (h < -0.9f) return false;  // agua funda: o mar fecha a ilha
    float rise = h - pos.y;
    if (grounded_) return rise <= 0.9f * stepLen + 0.03f;  // inclinacao maxima ~42 graus
    return rise <= 0.3f;
}

void Player::resolveCollisions(const World& w) {
    for (int iter = 0; iter < 3; ++iter) {
        for (const CircleCollider& c : w.circles()) {
            if (pos.y + kHeight < c.y0 || pos.y > c.y1) continue;
            float dx = pos.x - c.x, dz = pos.z - c.z, rr = c.r + kRadius;
            float d2 = dx * dx + dz * dz;
            if (d2 >= rr * rr) continue;
            float d = std::sqrt(d2);
            if (d < 1e-5f) { dx = 1.0f; dz = 0.0f; d = 1.0f; }
            float push = rr - d;
            pos.x += dx / d * push;
            pos.z += dz / d * push;
        }
        for (const BoxCollider& b : w.boxes()) {
            if (pos.y + kHeight < b.y0 || pos.y > b.y1) continue;
            float c = std::cos(b.yaw), s = std::sin(b.yaw);
            float dx = pos.x - b.x, dz = pos.z - b.z;
            float lx = c * dx - s * dz, lz = s * dx + c * dz;  // mundo -> local
            float qx = clampf(lx, -b.hx, b.hx), qz = clampf(lz, -b.hz, b.hz);
            float ex = lx - qx, ez = lz - qz, d2 = ex * ex + ez * ez;
            float px = 0.0f, pz = 0.0f;
            if (d2 > 1e-8f) {
                if (d2 >= kRadius * kRadius) continue;
                float d = std::sqrt(d2), push = kRadius - d;
                px = ex / d * push;
                pz = ez / d * push;
            } else {  // centro dentro da caixa: empurra pela borda mais proxima
                float ox = b.hx - std::fabs(lx), oz = b.hz - std::fabs(lz);
                if (ox < oz) px = (lx >= 0 ? 1.0f : -1.0f) * (ox + kRadius);
                else pz = (lz >= 0 ? 1.0f : -1.0f) * (oz + kRadius);
            }
            pos.x += c * px + s * pz;  // local -> mundo
            pos.z += -s * px + c * pz;
        }
    }
}

void Player::update(float dt, float mx, float my, float camYaw, bool jump, bool run, const World& world) {
    float len = std::sqrt(mx * mx + my * my);
    float mag = std::min(len, 1.0f);
    Vec3 dir(0, 0, 0);
    if (len > 0.001f) {
        Vec3 fwd(-std::sin(camYaw), 0, -std::cos(camYaw)), right(std::cos(camYaw), 0, -std::sin(camYaw));
        dir = normalize(right * mx + fwd * my);
        dir.y = 0.0f;
    }
    const bool moving = mag > 0.05f;
    if (flying) {  // voo livre (debug)
        if (moving) {
            yaw += wrapAngle(std::atan2(dir.x, dir.z) - yaw) * (1.0f - std::exp(-14.0f * dt));
            float sp = (run ? 30.0f : 18.0f) * speedMul * mag;
            pos.x += dir.x * sp * dt;
            pos.z += dir.z * sp * dt;
        }
        pos.x = clampf(pos.x, -635.0f, 635.0f);
        pos.z = clampf(pos.z, -635.0f, 635.0f);
        pos.y = clampf(pos.y + flyVert * 12.0f * speedMul * dt, std::max(World::height(pos.x, pos.z), 0.0f), 450.0f);
        velY_ = 0.0f;
        grounded_ = false;
        return;
    }
    if (moving) {
        float target = std::atan2(dir.x, dir.z);
        yaw += wrapAngle(target - yaw) * (1.0f - std::exp(-14.0f * dt));
        float speed = (run ? 8.2f : 4.8f) * mag * speedMul;
        Vec3 step = dir * (speed * dt);
        float stepLen = std::sqrt(step.x * step.x + step.z * step.z);
        if (canStand(world, pos.x + step.x, pos.z + step.z, stepLen)) {
            pos.x += step.x; pos.z += step.z;
        } else if (canStand(world, pos.x + step.x, pos.z, std::fabs(step.x))) {
            pos.x += step.x;
        } else if (canStand(world, pos.x, pos.z + step.z, std::fabs(step.z))) {
            pos.z += step.z;
        }
    }
    resolveCollisions(world);  // todo frame (mesmo parado): nunca fica preso/dentro de pedra ou parede

    const bool wasGrounded = grounded_;
    bool jumped = false;
    if (jump && grounded_) { velY_ = 7.6f; jumped = true; }
    velY_ -= 22.0f * dt;
    pos.y += velY_ * dt;
    float gh = World::height(pos.x, pos.z);
    if (pos.y <= gh) { pos.y = gh; velY_ = 0.0f; grounded_ = true; }
    else if (wasGrounded && !jumped && pos.y - gh < 0.5f) { pos.y = gh; velY_ = 0.0f; grounded_ = true; }
    else grounded_ = false;

    if (pos.y < -20.0f) reset(spawn_);
}

}  // namespace br
