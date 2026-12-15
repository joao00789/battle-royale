#include "camera/OrbitCamera.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include "world/HouseSpec.h"
#include "world/World.h"

namespace br {

namespace {
constexpr float kCamR = 0.28f;   // "espessura" da camera nas colisoes

// teto da casa onde (x,z,y) esta dentro (altura absoluta do forro), ou -1 se fora de casas
float ceilingAt(const World& w, float x, float z, float y) {
    for (const HouseInfo& h : w.houses()) {
        float dx = x - h.x, dz = z - h.z;
        if (dx * dx + dz * dz > 20.0f * 20.0f) continue;
        float c = std::cos(h.yaw), s = std::sin(h.yaw);
        float lx = c * dx - s * dz, lz = s * dx + c * dz;
        const HouseSpec& sp = kHouses[h.variant];
        bool in;
        float wallH = sp.wallH;
        if (h.variant == 3) { in = lhouse::onRoof(lx, lz); wallH = 3.2f; }
        else in = std::fabs(lx) < sp.hw + 0.2f && std::fabs(lz) < sp.hd + 0.2f;
        if (in && y < h.y + wallH - 0.3f) return h.y + wallH - 0.05f;
    }
    return -1.0f;
}

// o segmento a->b atravessa uma parede? devolve a fracao (0..1) do primeiro impacto (ou 1)
float sweepWalls(const World& w, const Vec3& a, const Vec3& b) {
    float best = 1.0f;
    const float minX = std::min(a.x, b.x) - 2.0f, maxX = std::max(a.x, b.x) + 2.0f, minZ = std::min(a.z, b.z) - 2.0f, maxZ = std::max(a.z, b.z) + 2.0f;
    std::vector<const BoxCollider*> near;
    for (const BoxCollider& bx : w.boxes()) {
        float r = std::max(bx.hx, bx.hz) * 1.5f + 1.0f;
        if (bx.x < minX - r || bx.x > maxX + r || bx.z < minZ - r || bx.z > maxZ + r) continue;
        near.push_back(&bx);
    }
    if (near.empty()) return 1.0f;
    const int steps = 28;
    for (int i = 1; i <= steps; ++i) {
        float t = float(i) / float(steps);
        Vec3 p = lerp(a, b, t);
        bool hit = false;
        for (const BoxCollider* bx : near) {
            if (p.y < bx->y0 - kCamR || p.y > bx->y1 + kCamR) continue;
            float dx = p.x - bx->x, dz = p.z - bx->z, c = std::cos(bx->yaw), s = std::sin(bx->yaw);
            float lx = c * dx - s * dz, lz = s * dx + c * dz;
            if (std::fabs(lx) < bx->hx + kCamR && std::fabs(lz) < bx->hz + kCamR) { hit = true; break; }
        }
        if (hit) { best = std::max(0.0f, (float(i - 1) / float(steps))); break; }
    }
    return best;
}
}  // namespace

void OrbitCamera::update(float dt, const World& world, const Vec3& playerPos, float deltaYaw, float deltaPitch) {
    yaw_ -= deltaYaw;  // arrastar para a direita gira a visao para a direita
    pitch_ = clampf(pitch_ + deltaPitch, -0.45f, 1.35f);
    Vec3 head = playerPos + Vec3(0, eye_, 0);
    if (first_) { target_ = head; first_ = false; curDist_ = dist_; }
    else target_ = target_ + (head - target_) * (1.0f - std::exp(-18.0f * dt));
    Vec3 back(std::cos(pitch_) * std::sin(yaw_), std::sin(pitch_), std::cos(pitch_) * std::cos(yaw_));
    Vec3 right(std::cos(yaw_), 0.0f, -std::sin(yaw_));   // direita da camera (horizontal)
    Vec3 pivot = target_ + right * shoulder_;
    // se o ombro bate numa parede (encostado), recua o pivo para o jogador
    {
        float t = sweepWalls(world, target_, pivot);
        pivot = lerp(target_, pivot, t);
    }
    // dentro de casa: a camera fica abaixo do forro
    float ceil = ceilingAt(world, playerPos.x, playerPos.z, playerPos.y);
    inside_ = ceil > 0.0f;
    Vec3 desired = pivot + back * dist_;
    if (inside_ && desired.y > ceil - kCamR) desired.y = ceil - kCamR;
    // varredura de paredes: a camera nunca atravessa; encosta e chega mais perto
    float t = sweepWalls(world, pivot, desired);
    float hitDist = std::max(0.6f, length(desired - pivot) * t);
    if (hitDist < curDist_) curDist_ = hitDist;
    else curDist_ += (hitDist - curDist_) * (1.0f - std::exp(-5.0f * dt));
    Vec3 dirv = normalize(desired - pivot);
    pos_ = pivot + dirv * std::min(curDist_, length(desired - pivot));
    float th = world.terrainHeight(pos_.x, pos_.z), lv = 0.0f;
    float minY = th + 0.4f;
    if (world.waterDistance(pos_.x, pos_.z, th, &lv) < 0.0f) minY = std::max(minY, lv + 0.5f);  // nao atravessa o chao nem a agua
    if (pos_.y < minY) pos_.y = minY;
    forward_ = normalize(Vec3(-back.x, -back.y, -back.z));
    target_ = target_;  // (pivo deslocado so afeta a posicao)
    // ponto observado: a frente do pivo, paralelo a direcao da mira
    lookAt_ = pivot + forward_ * 20.0f;
}

CameraParams OrbitCamera::params() const {
    CameraParams c;
    c.pos = pos_;
    c.fovY = fov_;
    c.forward = normalize(lookAt_ - pos_);
    c.right = normalize(cross(c.forward, Vec3(0, 1, 0)));
    c.up = cross(c.right, c.forward);
    c.view = Mat4::lookAt(pos_, lookAt_, Vec3(0, 1, 0));
    return c;
}

}  // namespace br
