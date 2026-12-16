#include "player/Player.h"
#include <algorithm>
#include <cmath>

namespace br {

void Player::reset(const Vec3& p) {
    spawn_ = p;
    pos = p;
    velY_ = 0.0f;
    grounded_ = true;
    swimming_ = false;
    climbing_ = false;
}

bool Player::canStand(const World& w, float nx, float nz, float stepLen) const {
    const float lim = kWorldSize * 0.5f - 12.0f;  // limite do mar nadavel
    if (std::fabs(nx) > lim || std::fabs(nz) > lim) return false;
    float h = w.groundHeight(nx, nz, pos.y);
    float level = 0.0f;
    bool inWater = w.waterDistance(nx, nz, h, &level) < 0.0f;
    float depth = inWater ? level - h : 0.0f;
    if (swimming_) {
        if (depth > kSwimDepth - 0.2f) return true;       // continua nadando
        return h <= level + 1.0f;                          // sair da agua: margem de ate 1 m acima da superficie
    }
    if (inWater && depth > kSwimDepth) return true;        // entrar na agua funda: passa a nadar
    float rise = h - pos.y;
    if (grounded_) {
        if (rise <= 0.9f * stepLen + 0.03f) return true;  // inclinacao maxima ~42 graus
        // soleira da casa: o piso interno pode ficar ate ~0,55 m acima do terreno ao redor (degrau)
        return rise <= 0.55f && h > w.terrainHeight(nx, nz) + 0.01f;
    }
    return rise <= 0.3f;
}

void Player::resolveCollisions(const World& w) {
    for (int iter = 0; iter < 3; ++iter) {
        for (int ci : w.nearCircles(pos.x, pos.z)) {
            const CircleCollider& c = w.circles()[size_t(ci)];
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
        for (int bi : w.nearBoxes(pos.x, pos.z)) {
            const BoxCollider& b = w.boxes()[size_t(bi)];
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
    runBlend_ += ((run ? 1.0f : 0.0f) - runBlend_) * (1.0f - std::exp(-7.0f * dt));   // transicao andar <-> correr
    Vec3 dir(0, 0, 0);
    if (len > 0.001f) {
        Vec3 fwd(-std::sin(camYaw), 0, -std::cos(camYaw)), right(std::cos(camYaw), 0, -std::sin(camYaw));
        dir = normalize(right * mx + fwd * my);
        dir.y = 0.0f;
    }
    const bool moving = mag > 0.05f;
    if (moving) {
        float target = std::atan2(dir.x, dir.z);
        yaw += wrapAngle(target - yaw) * (1.0f - std::exp(-14.0f * dt));
        float speed = (swimming_ ? (run ? 4.2f : 2.8f) * mag : (4.8f + 3.4f * runBlend_) * mag) * speedScale;
        if (!swimming_) {  // vadeando: agua acima do joelho desacelera
            float lv = 0.0f, g0 = world.groundHeight(pos.x, pos.z, pos.y);
            if (world.waterDistance(pos.x, pos.z, g0, &lv) < 0.0f && lv - g0 > 0.45f) speed *= 0.75f;
        }
        Vec3 step = dir * (speed * dt);
        float stepLen = std::sqrt(step.x * step.x + step.z * step.z);
        if (canStand(world, pos.x + step.x, pos.z + step.z, stepLen)) {
            pos.x += step.x; pos.z += step.z;
        } else if (canStand(world, pos.x + step.x, pos.z, std::fabs(step.x))) {
            pos.x += step.x;
        } else if (canStand(world, pos.x, pos.z + step.z, std::fabs(step.z))) {
            pos.z += step.z;
        }
        resolveCollisions(world);
    }

    swimTime_ += dt;
    // estado de nado (com histerese): fundo > 1,15 m entra; < 0,95 m sai
    {
        float g = world.groundHeight(pos.x, pos.z, pos.y), lv = 0.0f;
        bool inWater = world.waterDistance(pos.x, pos.z, g, &lv) < 0.0f;
        float depth = inWater ? lv - g : 0.0f;
        bool was = swimming_;
        if (!swimming_ && depth > kSwimDepth) swimming_ = true;
        else if (swimming_ && depth < kSwimDepth - 0.2f) { swimming_ = false; climbing_ = true; }
        if (swimming_) {
            float target = lv - kFeetBelowSurface + std::sin(swimTime_ * 2.2f) * 0.035f;  // boia suavemente
            pos.y += (target - pos.y) * std::min(1.0f, 9.0f * dt);
            velY_ = 0.0f;
            grounded_ = false;
            return;
        }
        if (was && !swimming_) velY_ = 0.0f;
    }

    const bool wasGrounded = grounded_;
    bool jumped = false;
    if (jump && grounded_) { velY_ = 7.6f; jumped = true; }
    velY_ -= 22.0f * dt;
    pos.y += velY_ * dt;
    float gh = world.groundHeight(pos.x, pos.z, pos.y);
    if (climbing_ && pos.y < gh - 0.02f) {  // saindo da agua: sobe a margem em ~0,2 s, sem teleporte
        pos.y += std::min(gh - pos.y, 6.0f * dt);
        velY_ = 0.0f;
        grounded_ = true;
    } else if (pos.y <= gh) { pos.y = gh; velY_ = 0.0f; grounded_ = true; climbing_ = false; }
    else if (wasGrounded && !jumped && pos.y - gh < 0.5f) { pos.y = gh; velY_ = 0.0f; grounded_ = true; }
    else grounded_ = false;
    if (pos.y >= gh - 0.02f) climbing_ = false;

    if (pos.y < -20.0f) reset(spawn_);
}

}  // namespace br
