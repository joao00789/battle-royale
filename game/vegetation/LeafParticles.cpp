#include "vegetation/LeafParticles.h"
#include <algorithm>
#include <cmath>
#include "shaders/Shaders.h"

namespace br {

namespace {
constexpr float kNearRadius = 42.0f;   // so arvores a ate 42 m da camera soltam folhas
constexpr float kLife = 11.0f;
constexpr int kFloats = 8;             // pos.xyz, tamanho, cor.rgb, fase/giro (empacotado)
}  // namespace

float LeafParticles::rnd() {
    seed_ = seed_ * 1664525u + 1013904223u;
    return float(seed_ >> 8) / 16777216.0f;
}

bool LeafParticles::init(const World& world, int maxParticles) {
    world_ = &world;
    max_ = maxParticles;
    allTrees_.clear();
    for (const Placement& p : world.props())
        if (p.category == kTree) allTrees_.push_back({p.pos, p.scale, p.variant});
    if (!shader_.build(shaders::kLeafVS, shaders::kLeafFS)) return false;
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, 512 * kFloats * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, kFloats * 4, (void*)0);
    glVertexAttribDivisor(0, 1);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, kFloats * 4, (void*)16);
    glVertexAttribDivisor(1, 1);
    glBindVertexArray(0);
    return true;
}

void LeafParticles::shutdown() {
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    vbo_ = vao_ = 0;
    shader_.destroy();
}

void LeafParticles::refreshTrees(const Vec3& cam) {
    nearTrees_.clear();
    for (const TreeRef& t : allTrees_) {
        if (t.variant == 1) continue;  // pinheiro: agulhas, nao solta folhas grandes
        float dx = t.pos.x - cam.x, dz = t.pos.z - cam.z;
        if (dx * dx + dz * dz < kNearRadius * kNearRadius) nearTrees_.push_back(t);
    }
}

void LeafParticles::spawn() {
    if (nearTrees_.empty()) return;
    const TreeRef& t = nearTrees_[size_t(rnd() * float(nearTrees_.size())) % nearTrees_.size()];
    // copas medem ~12 m de altura x 9 m de largura (antes da escala); folhas nascem na parte de baixo/borda da copa
    float a = rnd() * 6.2831853f, r = std::sqrt(rnd()) * 3.6f * t.scale;
    P p;
    p.pos = Vec3(t.pos.x + std::cos(a) * r, t.pos.y + (t.variant == 3 ? 3.0f + rnd() * 5.0f : 5.5f + rnd() * 4.5f) * t.scale, t.pos.z + std::sin(a) * r);
    p.vy = 0.55f + rnd() * 0.45f;
    p.size = 0.24f + rnd() * 0.14f;
    p.phase = rnd() * 6.28f; p.spin = (rnd() - 0.5f) * 3.0f; p.tumble = rnd() * 6.28f; p.life = 0.0f;
    float u = rnd();
    switch (t.variant) {
        case 0:  // redonda (outono): vermelho, laranja, amarelo
            p.color = u < 0.4f ? Vec3(0.88f, 0.20f, 0.10f) : (u < 0.75f ? Vec3(0.98f, 0.48f, 0.08f) : Vec3(0.99f, 0.80f, 0.15f)); break;
        case 2:  // rosa: petalas
            p.color = u < 0.6f ? Vec3(1.0f, 0.62f, 0.78f) : Vec3(0.95f, 0.42f, 0.66f); break;
        default: // salgueiro: verde claro
            p.color = u < 0.5f ? Vec3(0.55f, 0.85f, 0.22f) : Vec3(0.78f, 0.90f, 0.30f); break;
    }
    if (alive_ < size_t(max_)) { parts_.push_back(p); ++alive_; }
}

void LeafParticles::update(float dt, const Vec3& cam) {
    if (!world_) return;
    if (dt > 0.1f) dt = 0.1f;
    bool teleported = std::hypot(cam.x - lastCam_.x, cam.z - lastCam_.z) > 40.0f;
    refreshTimer_ -= dt;
    if (refreshTimer_ <= 0.0f || teleported) { refreshTrees(cam); refreshTimer_ = 1.0f; }
    lastCam_ = cam;
    int steps = 1;
    float step = dt;
    if (teleported) { parts_.clear(); alive_ = 0; steps = 120; step = 0.1f; }  // pre-aquece: ja ha folhas no ar ao chegar
    const float rate = float(max_) / kLife;
    for (int s = 0; s < steps; ++s) {
        time_ += step;
        spawnAcc_ += rate * step;
        while (spawnAcc_ >= 1.0f) { spawnAcc_ -= 1.0f; spawn(); }
        for (size_t i = 0; i < alive_;) {
            P& p = parts_[i];
            p.life += step;
            // vento: mesma direcao geral do balanco das arvores, com rajadas
            float gust = 0.65f + 0.35f * std::sin(time_ * 0.45f + p.pos.x * 0.02f);
            float wx = (0.9f + 0.7f * std::sin(time_ * 0.6f + p.pos.z * 0.03f)) * gust;
            float wz = 0.35f * std::cos(time_ * 0.5f + p.pos.x * 0.04f) * gust;
            p.pos.x += (wx + std::sin(time_ * 1.9f + p.phase) * 0.55f) * step;
            p.pos.z += (wz + std::cos(time_ * 1.5f + p.phase * 1.3f) * 0.55f) * step;
            p.pos.y -= (p.vy * (0.75f + 0.25f * std::cos(time_ * 2.3f + p.phase))) * step;
            p.phase += p.spin * step;
            float ground = std::fmax(world_->terrainHeight(p.pos.x, p.pos.z), 0.05f);
            bool dead = p.pos.y < ground + 0.03f || p.life > kLife * 1.8f;
            if (dead) { parts_[i] = parts_[alive_ - 1]; --alive_; parts_.pop_back(); }
            else ++i;
        }
    }
}

void LeafParticles::draw(const Mat4& viewProj, const CameraParams& cam, float time, const Vec3& fog, float fogStart, float fogEnd) {
    if (alive_ == 0 || !vao_) return;
    gpu_.clear();
    size_t n = std::min<size_t>(alive_, 512);
    for (size_t i = 0; i < n; ++i) {
        const P& p = parts_[i];
        float fade = std::fmin(1.0f, p.life * 1.5f);  // surge pequena e cresce, evita "pop"
        gpu_.insert(gpu_.end(), {p.pos.x, p.pos.y, p.pos.z, p.size * fade, p.color.x, p.color.y, p.color.z, p.phase + p.tumble * 0.0f});
    }
    shader_.use();
    glUniformMatrix4fv(shader_.uniform("uViewProj"), 1, GL_FALSE, viewProj.m);
    glUniform3f(shader_.uniform("uRight"), cam.right.x, cam.right.y, cam.right.z);
    glUniform3f(shader_.uniform("uUp"), cam.up.x, cam.up.y, cam.up.z);
    glUniform3f(shader_.uniform("uCamPos"), cam.pos.x, cam.pos.y, cam.pos.z);
    glUniform3f(shader_.uniform("uFogColor"), fog.x, fog.y, fog.z);
    glUniform1f(shader_.uniform("uFogStart"), fogStart);
    glUniform1f(shader_.uniform("uFogEnd"), fogEnd);
    glUniform1f(shader_.uniform("uTime"), time);
    glDisable(GL_CULL_FACE);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(n * kFloats * sizeof(float)), gpu_.data());
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, GLsizei(n));
    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);
}

}  // namespace br
