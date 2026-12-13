#include "water/WaterBodies.h"
#include <algorithm>
#include <cmath>
#include "math/Noise.h"
#include "world/TerrainFunction.h"

namespace br {

namespace {
constexpr float kCell = 32.0f;
constexpr int kGridN = int(kWorldSize / kCell);
constexpr float kBank = 5.0f, kFade = 14.0f;

int cellOf(float v) {
    int i = int(std::floor((v + kWorldSize * 0.5f) / kCell));
    return std::max(0, std::min(kGridN - 1, i));
}

// perfil do leito: dentro da agua afunda suavemente; fora, a margem sobe ate o terreno natural
float profile(float h, float level, float e, float depth, float inner) {
    if (e < 0.0f) {
        float t = clampf(-e / inner, 0.0f, 1.0f);
        return level - depth * smoothstepf(0.0f, 1.0f, t);
    }
    float raised = std::max(h, level + 0.30f);
    if (e < kBank) return lerpf(level, raised, smoothstepf(0.0f, kBank, e));
    if (e < kBank + kFade) return lerpf(raised, h, smoothstepf(kBank, kBank + kFade, e));
    return h;
}
}  // namespace

float lakeEdgeFactor(const LakeDef& l, float dx, float dz) {
    float a = std::atan2(dz, dx);
    return 1.0f + 0.16f * std::sin(2.0f * a + l.ph[0]) + 0.10f * std::sin(3.0f * a + l.ph[1]) + 0.06f * std::sin(5.0f * a + l.ph[2]);
}

const WaterBodies& WaterBodies::get() {
    static const WaterBodies instance;
    return instance;
}

WaterBodies::WaterBodies() {
    // ---- lagos e lagoas (posicoes escolhidas em terreno plano da planicie, ver docs) ----
    struct L { float x, z, r; WaterKind k; };
    const L defs[] = {
        {-215.0f, -40.0f, 40.0f, WaterKind::Lake},   // lago da area de demonstracao
        {-20.0f, -312.0f, 46.0f, WaterKind::Lake},
        {120.0f, -132.0f, 32.0f, WaterKind::Lake},
        {288.0f, 4.0f, 15.0f, WaterKind::Pond},
        {-250.0f, 115.0f, 14.0f, WaterKind::Pond},
    };
    int idx = 0;
    for (const L& d : defs) {
        LakeDef l{};
        l.x = d.x; l.z = d.z; l.radius = d.r; l.kind = d.k;
        for (int i = 0; i < 3; ++i) l.ph[i] = hash2(idx, i, 555u) * 6.28f;
        // nivel = um pouco abaixo da borda mais baixa do entorno (evita agua pendurada num lado)
        float rim = 1e9f;
        for (int a = 0; a < 16; ++a) {
            float ang = float(a) * 2.0f * kPi / 16.0f;
            float f = lakeEdgeFactor(l, std::cos(ang), std::sin(ang));
            float rr = d.r * f + 6.0f;
            rim = std::min(rim, baseHeight(d.x + std::cos(ang) * rr, d.z + std::sin(ang) * rr));
        }
        rim = std::min(rim, baseHeight(d.x, d.z));
        l.level = rim - 0.35f;
        l.depth = d.k == WaterKind::Pond ? 1.6f : 3.4f;
        lakes_.push_back(l);
        ++idx;
    }
    // ---- rios e riachos: saem de lagos e descem ate o mar ----
    traceRiver(-215.0f - 40.0f, -40.0f, lakes_[0].level, 3.4f, WaterKind::River, -1.0f, 0.0f);
    traceRiver(-20.0f, -312.0f - 46.0f, lakes_[1].level, 3.2f, WaterKind::River, 0.0f, -1.0f);
    traceRiver(120.0f + 32.0f, -132.0f, lakes_[2].level, 3.0f, WaterKind::River, 1.0f, 0.0f);
    traceRiver(60.0f, -20.0f, 5.0f, 1.7f, WaterKind::Stream, 0.6f, -0.8f);  // riacho que desce da colina
    buildGrid();
}

void WaterBodies::traceRiver(float sx, float sz, float startLevel, float hw, WaterKind kind, float dirX, float dirZ) {
    RiverDef r;
    r.kind = kind;
    float x = sx, z = sz;
    float heading = std::atan2(dirZ, dirX);
    const float step = 5.0f;
    std::vector<Vec3> path;
    path.push_back(Vec3(x, 0, z));
    for (int i = 0; i < 520; ++i) {
        const float e = 6.0f;
        float gx = (baseHeight(x + e, z) - baseHeight(x - e, z)) / (2 * e);
        float gz = (baseHeight(x, z + e) - baseHeight(x, z - e)) / (2 * e);
        float rl = std::sqrt(x * x + z * z) + 1e-3f;
        // direcao desejada: morro abaixo + para fora da ilha; a curva por passo e limitada (sem lacos)
        float des = std::atan2(-gz * 10.0f + (z / rl) * 0.9f, -gx * 10.0f + (x / rl) * 0.9f);
        float diff = wrapAngle(des - heading);
        heading += clampf(diff, -0.085f, 0.085f) + std::sin(float(i) * 0.16f + sx * 0.011f) * 0.030f;
        x += std::cos(heading) * step;
        z += std::sin(heading) * step;
        path.push_back(Vec3(x, 0, z));
        if (baseHeight(x, z) < 0.25f) {
            for (int k = 0; k < 3; ++k) { x += std::cos(heading) * step; z += std::sin(heading) * step; path.push_back(Vec3(x, 0, z)); }
            break;
        }
        if (std::fabs(x) > kWorldSize * 0.5f - 40 || std::fabs(z) > kWorldSize * 0.5f - 40) break;
    }
    // niveis: so descem; bem abaixo do terreno natural do eixo; foz encosta no nivel do mar
    float prev = startLevel;
    const int n = int(path.size());
    for (int i = 0; i < n; ++i) {
        float b = baseHeight(path[i].x, path[i].z);
        float lv = std::min(prev - 0.015f, b - 0.32f);
        if (i == 0) lv = startLevel;
        lv = std::max(lv, 0.02f);
        float t = float(i) / float(std::max(1, n - 1));
        float w = hw * (1.0f + 0.45f * smoothstepf(0.5f, 1.0f, t));
        r.pts.push_back({path[i].x, path[i].z, lv, w});
        prev = lv;
    }
    // suaviza posicoes (media movel) para tirar quinas
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 1; i + 1 < n; ++i) {
            r.pts[i].x = 0.25f * r.pts[i - 1].x + 0.5f * r.pts[i].x + 0.25f * r.pts[i + 1].x;
            r.pts[i].z = 0.25f * r.pts[i - 1].z + 0.5f * r.pts[i].z + 0.25f * r.pts[i + 1].z;
        }
    if (n >= 4) rivers_.push_back(std::move(r));
}

void WaterBodies::buildGrid() {
    grid_.assign(kGridN * kGridN, {});
    for (int ri = 0; ri < int(rivers_.size()); ++ri) {
        const RiverDef& r = rivers_[ri];
        for (int si = 0; si + 1 < int(r.pts.size()); ++si) {
            const RiverPoint &a = r.pts[si], &b = r.pts[si + 1];
            float infl = std::max(a.halfWidth, b.halfWidth) + kBank + kFade;
            int i0 = cellOf(std::min(a.x, b.x) - infl), i1 = cellOf(std::max(a.x, b.x) + infl);
            int j0 = cellOf(std::min(a.z, b.z) - infl), j1 = cellOf(std::max(a.z, b.z) + infl);
            for (int j = j0; j <= j1; ++j)
                for (int i = i0; i <= i1; ++i) grid_[j * kGridN + i].push_back({ri, si});
        }
    }
}

float WaterBodies::freshDistance(float x, float z, float* levelOut) const {
    float best = 1e9f, lv = 0.0f;
    for (const LakeDef& l : lakes_) {
        float dx = x - l.x, dz = z - l.z;
        float d = std::sqrt(dx * dx + dz * dz);
        if (d > l.radius * 1.4f + 30.0f) continue;
        float e = d - l.radius * lakeEdgeFactor(l, dx, dz);
        if (e < best) { best = e; lv = l.level; }
    }
    const auto& cell = grid_[cellOf(z) * kGridN + cellOf(x)];
    for (const SegRef& s : cell) {
        const RiverPoint &a = rivers_[s.river].pts[s.seg], &b = rivers_[s.river].pts[s.seg + 1];
        float vx = b.x - a.x, vz = b.z - a.z;
        float t = clampf(((x - a.x) * vx + (z - a.z) * vz) / (vx * vx + vz * vz + 1e-6f), 0.0f, 1.0f);
        float px = a.x + vx * t - x, pz = a.z + vz * t - z;
        float e = std::sqrt(px * px + pz * pz) - lerpf(a.halfWidth, b.halfWidth, t);
        if (e < best) { best = e; lv = lerpf(a.level, b.level, t); }
    }
    if (levelOut) *levelOut = lv;
    return best;
}

float WaterBodies::carve(float x, float z, float h) const {
    for (const LakeDef& l : lakes_) {
        float dx = x - l.x, dz = z - l.z;
        float d = std::sqrt(dx * dx + dz * dz);
        float f = lakeEdgeFactor(l, dx, dz);
        float e = d - l.radius * f;
        if (e > kBank + kFade) continue;
        h = profile(h, l.level, e, l.depth, l.radius * f * 0.62f);
    }
    const auto& cell = grid_[cellOf(z) * kGridN + cellOf(x)];
    float bestE = 1e9f, bestLevel = 0, bestW = 1, bestDepth = 1;
    for (const SegRef& s : cell) {
        const RiverDef& r = rivers_[s.river];
        const RiverPoint &a = r.pts[s.seg], &b = r.pts[s.seg + 1];
        float vx = b.x - a.x, vz = b.z - a.z;
        float t = clampf(((x - a.x) * vx + (z - a.z) * vz) / (vx * vx + vz * vz + 1e-6f), 0.0f, 1.0f);
        float px = a.x + vx * t - x, pz = a.z + vz * t - z;
        float w = lerpf(a.halfWidth, b.halfWidth, t);
        float e = std::sqrt(px * px + pz * pz) - w;
        if (e < bestE) {
            bestE = e; bestLevel = lerpf(a.level, b.level, t); bestW = w;
            bestDepth = r.kind == WaterKind::Stream ? 0.7f : 1.25f;
        }
    }
    if (bestE < kBank + kFade) h = profile(h, bestLevel, bestE, bestDepth, std::max(0.8f, bestW * 0.8f));
    return h;
}

}  // namespace br
