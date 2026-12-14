#include "water/WaterRenderer.h"
#include <algorithm>
#include <cmath>
#include "core/Log.h"
#include "shaders/Shaders.h"

namespace br {

WaterStyle waterStyle(WaterKind kind) {
    switch (kind) {
        case WaterKind::Ocean:   // ondas maiores, mais intenso, azul profundo -> turquesa nas rasas
            return {0.34f, 0.17f, 1.05f, 0.0f, Vec3(0.55f, 0.96f, 0.86f), Vec3(0.10f, 0.70f, 0.84f), Vec3(0.04f, 0.28f, 0.62f), 7.0f, 0.17f, 0.50f, 0.97f};
        case WaterKind::Lake:    // ondas pequenas, reflexo tranquilo
            return {0.05f, 0.55f, 0.55f, 0.0f, Vec3(0.55f, 0.95f, 0.82f), Vec3(0.16f, 0.70f, 0.80f), Vec3(0.06f, 0.40f, 0.68f), 3.2f, 0.20f, 0.50f, 0.95f};
        case WaterKind::Pond:
            return {0.03f, 0.70f, 0.45f, 0.0f, Vec3(0.60f, 0.95f, 0.80f), Vec3(0.22f, 0.74f, 0.78f), Vec3(0.10f, 0.50f, 0.66f), 1.5f, 0.15f, 0.55f, 0.93f};
        default:                 // rios e riachos: correnteza direcional, ondas menores
            return {0.035f, 0.90f, 1.3f, 1.4f, Vec3(0.58f, 0.95f, 0.84f), Vec3(0.22f, 0.74f, 0.80f), Vec3(0.10f, 0.52f, 0.72f), 1.3f, 0.14f, 0.55f, 0.92f};
    }
}

void WaterRenderer::upload(Batch& b, const std::vector<float>& verts, const std::vector<uint32_t>& idx) {
    b.count = GLsizei(idx.size());
    glGenVertexArrays(1, &b.vao);
    glGenBuffers(1, &b.vbo);
    glGenBuffers(1, &b.ibo);
    glBindVertexArray(b.vao);
    glBindBuffer(GL_ARRAY_BUFFER, b.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(verts.size() * sizeof(float)), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, b.ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(idx.size() * sizeof(uint32_t)), idx.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));
    glBindVertexArray(0);
    batches_.push_back(b);
}

// Oceano: aneis quadrados concentricos, cada um com celulas o dobro do anterior (detalhe perto, simples longe).
// A malha acompanha a camera em passos de 64 m; as ondas sao funcoes do mundo, entao nada "nada" na tela.
void WaterRenderer::buildOcean(int cells) {
    std::vector<float> v;
    std::vector<uint32_t> idx;
    float c = 4.0f;
    float inner = 0.0f, outer = c * float(cells) * 0.5f;
    for (int ring = 0; ring < 5; ++ring) {
        // celulas dentro do anel: de -outer..outer menos o buraco [-inner, inner]
        int n = int(std::round(outer * 2.0f / c));
        auto vid = [&](int i, int j) {
            v.insert(v.end(), {-outer + float(i) * c, 0.0f, -outer + float(j) * c, 0.0f, 0.0f});
            return uint32_t(v.size() / 5 - 1);
        };
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i) {
                float x0 = -outer + float(i) * c, x1 = x0 + c, z0 = -outer + float(j) * c, z1 = z0 + c;
                if (ring > 0 && x0 >= -inner - 1e-3f && x1 <= inner + 1e-3f && z0 >= -inner - 1e-3f && z1 <= inner + 1e-3f) continue;
                uint32_t a = vid(i, j), b = vid(i, j + 1), cc = vid(i + 1, j), d = vid(i + 1, j + 1);
                idx.insert(idx.end(), {a, b, cc, cc, b, d});
            }
        inner = outer;
        outer *= 2.0f;
        c *= 2.0f;
    }
    Batch b;
    b.kind = WaterKind::Ocean;
    b.followCamera = true;
    upload(b, v, idx);
}

void WaterRenderer::buildLakes() {
    for (const LakeDef& l : WaterBodies::get().lakes()) {
        std::vector<float> v;
        std::vector<uint32_t> idx;
        const int rings = 10, seg = 40;
        float R = l.radius * 1.34f + 5.0f;
        v.insert(v.end(), {l.x, l.level, l.z, 0.0f, 0.0f});
        for (int r = 1; r <= rings; ++r)
            for (int s = 0; s < seg; ++s) {
                float a = 2.0f * kPi * float(s) / float(seg), rr = R * float(r) / float(rings);
                v.insert(v.end(), {l.x + std::cos(a) * rr, l.level, l.z + std::sin(a) * rr, 0.0f, 0.0f});
            }
        for (int s = 0; s < seg; ++s) idx.insert(idx.end(), {0u, 1u + uint32_t((s + 1) % seg), 1u + uint32_t(s)});
        for (int r = 1; r < rings; ++r)
            for (int s = 0; s < seg; ++s) {
                uint32_t a = 1u + uint32_t((r - 1) * seg + s), b = 1u + uint32_t((r - 1) * seg + (s + 1) % seg);
                uint32_t c = 1u + uint32_t(r * seg + s), d = 1u + uint32_t(r * seg + (s + 1) % seg);
                idx.insert(idx.end(), {a, c, b, b, c, d});
            }
        Batch b;
        b.kind = l.kind;
        upload(b, v, idx);
    }
}

void WaterRenderer::buildRivers() {
    for (const RiverDef& r : WaterBodies::get().rivers()) {
        std::vector<float> v;
        std::vector<uint32_t> idx;
        const int across = 7;
        const int n = int(r.pts.size());
        for (int i = 0; i < n; ++i) {
            const RiverPoint& p = r.pts[size_t(i)];
            const RiverPoint &a = r.pts[size_t(std::max(i - 1, 0))], &b = r.pts[size_t(std::min(i + 1, n - 1))];
            Vec3 t = normalize(Vec3(b.x - a.x, 0, b.z - a.z));
            Vec3 side(-t.z, 0, t.x);
            float half = p.halfWidth + 3.5f;
            for (int k = 0; k < across; ++k) {
                float f = (float(k) / float(across - 1) * 2.0f - 1.0f) * half;
                v.insert(v.end(), {p.x + side.x * f, p.level, p.z + side.z * f, t.x, t.z});
            }
        }
        for (int i = 0; i + 1 < n; ++i)
            for (int k = 0; k + 1 < across; ++k) {
                uint32_t a = uint32_t(i * across + k), b = uint32_t((i + 1) * across + k);
                idx.insert(idx.end(), {a, b, a + 1, a + 1, b, b + 1});
            }
        Batch bt;
        bt.kind = r.kind;
        upload(bt, v, idx);
    }
}

bool WaterRenderer::init(const World& world, const Texture& sky, Quality q) {
    sky_ = &sky;
    quality_ = q;
    QualitySettings qs = qualityPreset(q);
    reflect_ = qs.waterReflection;
    detail_ = qs.waterDetail;
    if (!shader_.build(shaders::kWaterVS, shaders::kWaterFS)) return false;
    static const char* names[] = {"uViewProj", "uTime", "uOffset", "uHm", "uHeightTex", "uWave", "uCamPos", "uLightDir", "uFogColor",
                                  "uFogStart", "uFogEnd", "uSky", "uShallow", "uMid", "uDeep", "uStyle", "uToggles"};
    for (int i = 0; i < 17; ++i) u_[i] = shader_.uniform(names[i]);
    if (!heightTex_.createHeightmap(world.heightGrid(), World::kGridN)) return false;
    buildOcean(qs.waterRingCells);
    buildLakes();
    buildRivers();
    LOGI("Agua: %zu malhas", batches_.size());
    return true;
}

void WaterRenderer::bindStyle(WaterKind kind) {
    WaterStyle s = waterStyle(kind);
    glUniform4f(u_[5], s.waveAmp, s.waveFreq, s.waveSpeed, s.flowSpeed);
    glUniform3f(u_[12], s.shallow.x, s.shallow.y, s.shallow.z);
    glUniform3f(u_[13], s.mid.x, s.mid.y, s.mid.z);
    glUniform3f(u_[14], s.deep.x, s.deep.y, s.deep.z);
    glUniform4f(u_[15], s.maxDepth, s.foamWidth, s.opacityShallow, s.opacityDeep);
}

void WaterRenderer::draw(const Mat4& viewProj, const CameraParams& cam, float time, const Vec3& light, const Vec3& fog, float fogStart, float fogEnd) {
    shader_.use();
    glUniformMatrix4fv(u_[0], 1, GL_FALSE, viewProj.m);
    glUniform1f(u_[1], time);
    glUniform3f(u_[3], -World::kSize * 0.5f, 1.0f / World::kCell, float(World::kGridN));
    glUniform1i(u_[4], 0);
    glUniform1i(u_[11], 1);
    glUniform3f(u_[6], cam.pos.x, cam.pos.y, cam.pos.z);
    glUniform3f(u_[7], light.x, light.y, light.z);
    glUniform3f(u_[8], fog.x, fog.y, fog.z);
    glUniform1f(u_[9], fogStart);
    glUniform1f(u_[10], fogEnd);
    glUniform2f(u_[16], reflect_ ? 1.0f : 0.0f, detail_ ? 1.0f : 0.0f);
    heightTex_.bind(0);
    sky_->bind(1);
    glActiveTexture(GL_TEXTURE0);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.0f, -2.0f);
    glDisable(GL_CULL_FACE);
    // rios e lagos primeiro, oceano por ultimo (mistura correta na foz)
    for (int pass = 0; pass < 2; ++pass)
        for (const Batch& b : batches_) {
            if ((pass == 0) == b.followCamera) continue;
            bindStyle(b.kind);
            float ox = 0.0f, oz = 0.0f;
            if (b.followCamera) { ox = std::floor(cam.pos.x / 64.0f) * 64.0f; oz = std::floor(cam.pos.z / 64.0f) * 64.0f; }
            glUniform2f(u_[2], ox, oz);
            glBindVertexArray(b.vao);
            glDrawElements(GL_TRIANGLES, b.count, GL_UNSIGNED_INT, nullptr);
        }
    glBindVertexArray(0);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
}

void WaterRenderer::shutdown() {
    for (Batch& b : batches_) {
        if (b.ibo) glDeleteBuffers(1, &b.ibo);
        if (b.vbo) glDeleteBuffers(1, &b.vbo);
        if (b.vao) glDeleteVertexArrays(1, &b.vao);
    }
    batches_.clear();
    heightTex_.destroy();
    shader_.destroy();
}

}  // namespace br
