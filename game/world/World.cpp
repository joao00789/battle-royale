#include "world/World.h"
#include <algorithm>
#include <cmath>
#include "math/Noise.h"

namespace br {

namespace {
constexpr float kHalf = World::kSize * 0.5f;
constexpr float kOccCell = 10.0f;
constexpr int kOccN = 66;
constexpr float kCasterCell = 16.0f;
constexpr int kCasterN = 42;

int gridIndex(float v, float cell, int n) {
    int i = static_cast<int>(std::floor((v + kHalf) / cell));
    return std::max(0, std::min(n - 1, i));
}

// Terreno plano o suficiente para uma construcao?
bool isBuildable(float x, float z, float radius) {
    float h = World::height(x, z);
    if (h < 1.8f || h > 7.5f) return false;
    if (World::slope(x, z) > 0.22f) return false;
    for (int i = 0; i < 8; ++i) {
        float a = 2.0f * kPi * float(i) / 8.0f;
        float hi = World::height(x + std::cos(a) * radius, z + std::sin(a) * radius);
        if (std::fabs(hi - h) > 1.3f) return false;
    }
    return true;
}
}  // namespace

float World::height(float x, float z) {
    float d = std::sqrt(x * x + z * z) / 230.0f;
    float n1 = fbm(x * 0.008f + 10.0f, z * 0.008f - 5.0f, 3, 11);
    float shape = d + (n1 - 0.5f) * 0.55f;
    float s = 1.0f - shape;  // positivo = terra firme
    if (s < 0.0f) return -7.0f * smoothstepf(0.0f, 0.5f, -s);
    float base = 3.5f * smoothstepf(0.0f, 0.5f, s);
    float hills = std::max(0.0f, fbm(x * 0.012f + 3.0f, z * 0.012f + 7.0f, 4, 23) - 0.47f) * 34.0f *
                  smoothstepf(0.15f, 0.5f, s);
    float detail = (fbm(x * 0.05f, z * 0.05f, 3, 31) - 0.5f) * 1.6f * smoothstepf(0.05f, 0.2f, s);
    return base + hills + detail;
}

float World::slope(float x, float z) {
    const float e = 0.8f;
    float dx = (height(x + e, z) - height(x - e, z)) / (2.0f * e);
    float dz = (height(x, z + e) - height(x, z - e)) / (2.0f * e);
    return std::sqrt(dx * dx + dz * dz);
}

float World::pathFactor(float x, float z) const {
    if (paths_.empty()) return 0.0f;
    float best = 1e12f;
    for (const PathSegment& s : paths_) {
        float vx = s.x1 - s.x0, vz = s.z1 - s.z0;
        float wx = x - s.x0, wz = z - s.z0;
        float t = clampf((wx * vx + wz * vz) / (vx * vx + vz * vz + 1e-6f), 0.0f, 1.0f);
        float dx = wx - vx * t, dz = wz - vz * t;
        best = std::min(best, dx * dx + dz * dz);
    }
    float d = std::sqrt(best);
    float w = 1.5f + valueNoise(x * 0.4f, z * 0.4f, 77) * 0.8f;
    return 1.0f - smoothstepf(w, w + 1.2f, d);
}

float World::shadowAt(float x, float z) const {
    if (casterGrid_.empty()) return 0.0f;
    int ci = gridIndex(x, kCasterCell, kCasterN), cj = gridIndex(z, kCasterCell, kCasterN);
    float sum = 0.0f;
    for (int dj = -1; dj <= 1; ++dj) {
        for (int di = -1; di <= 1; ++di) {
            int i = ci + di, j = cj + dj;
            if (i < 0 || j < 0 || i >= kCasterN || j >= kCasterN) continue;
            for (int idx : casterGrid_[j * kCasterN + i]) {
                const Caster& c = casters_[idx];
                float dx = x - c.x, dz = z - c.z;
                float d = std::sqrt(dx * dx + dz * dz);
                if (d < c.r) sum += c.strength * (1.0f - smoothstepf(0.25f * c.r, c.r, d));
            }
        }
    }
    return std::min(sum, 1.0f);
}

Vec3 World::terrainColor(float x, float z, float h, float sl) const {
    float n = fbm(x * 0.09f, z * 0.09f, 3, 41);
    float n2 = fbm(x * 0.5f, z * 0.5f, 2, 43);
    const Vec3 sandDry(0.95f, 0.86f, 0.64f), sandWet(0.76f, 0.66f, 0.48f);
    const Vec3 grassA(0.48f, 0.76f, 0.28f), grassB(0.30f, 0.60f, 0.25f), grassC(0.74f, 0.82f, 0.32f);
    const Vec3 rock(0.56f, 0.53f, 0.52f), dirt(0.64f, 0.48f, 0.32f);

    Vec3 grass = lerp(lerp(grassB, grassA, smoothstepf(0.3f, 0.7f, n)), grassC, smoothstepf(0.62f, 0.85f, n2) * 0.45f);
    Vec3 sand = lerp(sandWet, sandDry, smoothstepf(0.0f, 0.6f, h));
    float sandAmt = 1.0f - smoothstepf(0.9f, 1.7f, h + (n - 0.5f) * 0.9f);
    Vec3 c = lerp(grass, sand, sandAmt);
    c = lerp(c, rock, smoothstepf(0.5f, 0.85f, sl));
    c = lerp(c, rock * 0.9f, smoothstepf(10.0f, 14.0f, h) * 0.6f);

    float pf = pathFactor(x, z) * smoothstepf(0.4f, 0.9f, h);
    c = lerp(c, dirt * (0.92f + 0.16f * n2), pf * 0.9f);

    float sh = shadowAt(x, z);
    c = lerp(c, mul(c, Vec3(0.60f, 0.68f, 0.82f)), sh);
    return c;
}

bool World::isFree(float x, float z, float r) const {
    if (pathFactor(x, z) > 0.12f) return false;
    int ci = gridIndex(x, kOccCell, kOccN), cj = gridIndex(z, kOccCell, kOccN);
    for (int dj = -1; dj <= 1; ++dj) {
        for (int di = -1; di <= 1; ++di) {
            int i = ci + di, j = cj + dj;
            if (i < 0 || j < 0 || i >= kOccN || j >= kOccN) continue;
            for (int idx : occGrid_[j * kOccN + i]) {
                const Occ& o = occ_[idx];
                float dx = x - o.x, dz = z - o.z, rr = o.r + r;
                if (dx * dx + dz * dz < rr * rr) return false;
            }
        }
    }
    return true;
}

void World::addOcc(float x, float z, float r) {
    occ_.push_back({x, z, r});
    occGrid_[gridIndex(z, kOccCell, kOccN) * kOccN + gridIndex(x, kOccCell, kOccN)].push_back(int(occ_.size()) - 1);
}

void World::addCaster(float x, float z, float r, float strength) {
    casters_.push_back({x, z, r, strength});
}

void World::buildCasterGrid() {
    casterGrid_.assign(kCasterN * kCasterN, {});
    for (size_t i = 0; i < casters_.size(); ++i)
        casterGrid_[gridIndex(casters_[i].z, kCasterCell, kCasterN) * kCasterN + gridIndex(casters_[i].x, kCasterCell, kCasterN)]
            .push_back(int(i));
}

void World::addProp(int cat, int var, float x, float z, float yOffset, float yaw, float scale, const Vec3& tint) {
    props_.push_back({cat, var, Vec3(x, height(x, z) + yOffset, z), yaw, scale, tint});
}

void World::generate(uint32_t seed) {
    props_.clear(); circles_.clear(); boxes_.clear(); paths_.clear();
    villages_.clear(); occ_.clear(); casters_.clear();
    occGrid_.assign(kOccN * kOccN, {});
    casterGrid_.clear();
    Rng rng(seed);

    // ---- Vilas ----
    for (int attempt = 0; attempt < 4000 && villages_.size() < 4; ++attempt) {
        float x = rng.range(-210.0f, 210.0f), z = rng.range(-210.0f, 210.0f);
        if (!isBuildable(x, z, 14.0f)) continue;
        bool far = true;
        for (const Village& v : villages_)
            if (std::hypot(v.x - x, v.z - z) < 95.0f) far = false;
        if (far) villages_.push_back({x, z});
    }
    if (villages_.empty()) villages_.push_back({0.0f, 0.0f});

    // ---- Trilhas de terra ligando as vilas (com curvas suaves) ----
    for (size_t i = 0; i + 1 < villages_.size(); ++i) {
        const Village a = villages_[i], b = villages_[i + 1];
        float dx = b.x - a.x, dz = b.z - a.z, len = std::sqrt(dx * dx + dz * dz) + 1e-6f;
        float px = -dz / len, pz = dx / len;  // perpendicular
        float amp = rng.range(4.0f, 9.0f), phase = rng.range(0.0f, 6.28f);
        const int segs = 16;
        float prevX = a.x, prevZ = a.z;
        for (int s = 1; s <= segs; ++s) {
            float t = float(s) / float(segs);
            float off = std::sin(t * 2.0f * kPi + phase) * amp * std::sin(t * kPi);
            float cx = a.x + dx * t + px * off, cz = a.z + dz * t + pz * off;
            paths_.push_back({prevX, prevZ, cx, cz});
            prevX = cx; prevZ = cz;
        }
    }

    // ---- Casas ----
    for (const Village& v : villages_) {
        int want = 6 + rng.rangeInt(0, 3), placed = 0;
        for (int attempt = 0; attempt < 500 && placed < want; ++attempt) {
            float ang = rng.range(0.0f, 2.0f * kPi), rad = rng.range(7.0f, 26.0f);
            float x = v.x + std::cos(ang) * rad, z = v.z + std::sin(ang) * rad;
            int variant = rng.rangeInt(0, 2);
            float hw = kHouseHalfW[variant], hd = kHouseHalfD[variant];
            float footprint = std::max(hw, hd) + 1.2f;
            if (!isBuildable(x, z, footprint)) continue;
            if (!isFree(x, z, footprint)) continue;
            float yaw = std::atan2(v.x - x, v.z - z) + rng.range(-0.35f, 0.35f);
            float c = std::cos(yaw), s = std::sin(yaw), y = -1e9f;
            for (int cx = -1; cx <= 1; cx += 2)
                for (int cz = -1; cz <= 1; cz += 2) {
                    float lx = hw * float(cx), lz = hd * float(cz);
                    y = std::max(y, height(x + c * lx + s * lz, z - s * lx + c * lz));
                }
            props_.push_back({kHouse, variant, Vec3(x, y, z), yaw, 1.0f, Vec3(1, 1, 1)});
            boxes_.push_back({x, z, hw, hd, yaw, y - 1.0f, y + kHouseWall[variant] + 4.0f});
            addOcc(x, z, footprint);
            addCaster(x, z, std::max(hw, hd) + 2.6f, 0.45f);
            ++placed;
        }
    }

    // ---- Arvores (floresta) ----
    int trees = 0;
    for (int attempt = 0; attempt < 20000 && trees < 420; ++attempt) {
        float x = rng.range(-260.0f, 260.0f), z = rng.range(-260.0f, 260.0f);
        float h = height(x, z);
        if (h < 2.0f || h > 12.0f) continue;
        if (slope(x, z) > 0.5f) continue;
        float f = fbm(x * 0.018f + 50.0f, z * 0.018f + 80.0f, 3, 51);
        if (rng.uniform() > smoothstepf(0.45f, 0.62f, f) * 0.95f + 0.02f) continue;
        float sc = rng.range(0.85f, 1.35f);
        if (!isFree(x, z, 1.7f * sc)) continue;
        int variant = rng.uniform() < 0.07f ? 3 : rng.rangeInt(0, 2);
        float t = rng.range(0.92f, 1.08f);
        addProp(kTree, variant, x, z, -0.1f, rng.range(0.0f, 2.0f * kPi), sc, Vec3(t, t, t));
        circles_.push_back({x, z, 0.55f * sc, h - 1.0f, h + 12.0f});
        addOcc(x, z, 1.7f * sc);
        addCaster(x, z, 3.0f * sc, 0.32f);
        ++trees;
    }

    // ---- Palmeiras na praia ----
    int palms = 0;
    for (int attempt = 0; attempt < 8000 && palms < 90; ++attempt) {
        float x = rng.range(-290.0f, 290.0f), z = rng.range(-290.0f, 290.0f);
        float h = height(x, z);
        if (h < 0.55f || h > 1.7f) continue;
        if (slope(x, z) > 0.25f) continue;
        if (!isFree(x, z, 4.0f)) continue;
        float sc = rng.range(0.85f, 1.2f);
        addProp(kPalm, rng.rangeInt(0, 1), x, z, -0.1f, rng.range(0.0f, 2.0f * kPi), sc, Vec3(1, 1, 1));
        circles_.push_back({x, z, 0.4f * sc, h - 1.0f, h + 9.0f});
        addOcc(x, z, 2.5f);
        addCaster(x, z, 2.0f * sc, 0.2f);
        ++palms;
    }

    // ---- Pedras ----
    static const float rockRadius[4] = {1.0f, 1.3f, 0.8f, 1.7f};
    int rocks = 0;
    for (int attempt = 0; attempt < 9000 && rocks < 180; ++attempt) {
        float x = rng.range(-290.0f, 290.0f), z = rng.range(-290.0f, 290.0f);
        float h = height(x, z);
        if (h < -0.2f || h > 16.0f) continue;
        float sl = slope(x, z);
        float chance = sl > 0.3f ? 0.8f : (h < 1.3f ? 0.05f : 0.03f);
        if (rng.uniform() > chance) continue;
        float sc = sl > 0.3f ? rng.range(1.2f, 2.4f) : rng.range(0.7f, 1.5f);
        int variant = rng.rangeInt(0, 3);
        float rr = rockRadius[variant] * sc;
        if (!isFree(x, z, rr)) continue;
        float yaw = rng.range(0.0f, 2.0f * kPi);
        float tone = rng.range(0.92f, 1.08f);
        addProp(kRock, variant, x, z, -0.12f * sc, yaw, sc, Vec3(tone, tone, tone));
        circles_.push_back({x, z, rr * 0.8f, h - 1.0f, h + 2.2f * sc});
        addOcc(x, z, rr);
        addCaster(x, z, rr * 1.5f, 0.3f);
        ++rocks;
        int extra = rng.rangeInt(0, 2);
        for (int k = 0; k < extra; ++k) {
            float a = rng.range(0.0f, 2.0f * kPi), d = rr * rng.range(1.2f, 1.8f);
            float ex = x + std::cos(a) * d, ez = z + std::sin(a) * d;
            if (height(ex, ez) < -0.2f) continue;
            float esc = sc * rng.range(0.25f, 0.45f);
            if (!isFree(ex, ez, rockRadius[0] * esc)) continue;
            addProp(kRock, rng.rangeInt(0, 3), ex, ez, -0.1f * esc, rng.range(0.0f, 6.28f), esc, Vec3(tone, tone, tone));
            addOcc(ex, ez, rockRadius[0] * esc);
        }
    }

    // ---- Arbustos ----
    size_t treeCount = props_.size();
    for (size_t i = 0; i < treeCount; ++i) {
        if (props_[i].category != kTree || rng.uniform() > 0.45f) continue;
        float a = rng.range(0.0f, 2.0f * kPi), d = rng.range(2.4f, 3.8f);
        float x = props_[i].pos.x + std::cos(a) * d, z = props_[i].pos.z + std::sin(a) * d;
        if (height(x, z) < 1.6f || !isFree(x, z, 0.8f)) continue;
        float sc = rng.range(0.8f, 1.3f);
        addProp(kBush, rng.uniform() < 0.25f ? 1 : 0, x, z, -0.05f, rng.range(0.0f, 6.28f), sc, Vec3(1, 1, 1));
        addOcc(x, z, 0.8f);
    }
    for (int attempt = 0, bushes = 0; attempt < 3000 && bushes < 120; ++attempt) {
        float x = rng.range(-250.0f, 250.0f), z = rng.range(-250.0f, 250.0f);
        float h = height(x, z);
        if (h < 1.8f || h > 10.0f || slope(x, z) > 0.45f || !isFree(x, z, 0.9f)) continue;
        addProp(kBush, rng.uniform() < 0.3f ? 1 : 0, x, z, -0.05f, rng.range(0.0f, 6.28f), rng.range(0.8f, 1.4f), Vec3(1, 1, 1));
        addOcc(x, z, 0.9f);
        ++bushes;
    }

    buildCasterGrid();  // a partir daqui a cor do chao ja considera sombras de objetos

    // ---- Flores em manchas ----
    for (int patch = 0, made = 0; patch < 600 && made < 50; ++patch) {
        float cx = rng.range(-240.0f, 240.0f), cz = rng.range(-240.0f, 240.0f);
        float h = height(cx, cz);
        if (h < 1.8f || h > 10.0f || slope(cx, cz) > 0.3f || !isFree(cx, cz, 1.0f)) continue;
        int mainVar = rng.rangeInt(0, 2), count = rng.rangeInt(12, 28);
        for (int k = 0; k < count; ++k) {
            float fx = cx + rng.range(-4.0f, 4.0f), fz = cz + rng.range(-4.0f, 4.0f);
            if ((fx - cx) * (fx - cx) + (fz - cz) * (fz - cz) > 16.0f) continue;
            if (height(fx, fz) < 1.5f || !isFree(fx, fz, 0.1f)) continue;
            int var = rng.uniform() < 0.2f ? rng.rangeInt(0, 2) : mainVar;
            addProp(kFlower, var, fx, fz, 0.0f, rng.range(0.0f, 6.28f), rng.range(0.9f, 1.4f), Vec3(1, 1, 1));
        }
        ++made;
    }

    // ---- Grama ----
    int grass = 0;
    for (float gx = -260.0f; gx < 260.0f && grass < 15000; gx += 1.7f) {
        for (float gz = -260.0f; gz < 260.0f && grass < 15000; gz += 1.7f) {
            float x = gx + rng.range(-0.8f, 0.8f), z = gz + rng.range(-0.8f, 0.8f);
            float h = height(x, z);
            if (h < 0.9f) continue;
            float sl = slope(x, z);
            if (sl > 0.65f) continue;
            float dens = lerpf(0.12f, 0.6f, smoothstepf(0.3f, 0.7f, fbm(x * 0.03f + 5.0f, z * 0.03f - 8.0f, 2, 61)));
            dens *= smoothstepf(0.9f, 1.9f, h);
            if (rng.uniform() > dens) continue;
            if (!isFree(x, z, 0.0f)) continue;
            Vec3 tint = terrainColor(x, z, h, sl) * rng.range(1.0f, 1.18f);
            tint = Vec3(clampf(tint.x, 0, 1.2f), clampf(tint.y * 1.05f, 0, 1.2f), clampf(tint.z * 0.92f, 0, 1.2f));
            addProp(kGrass, rng.uniform() < 0.3f ? 1 : 0, x, z, -0.02f, rng.range(0.0f, 6.28f), rng.range(0.8f, 1.4f), tint);
            ++grass;
        }
    }

    // ---- Ponto de partida do jogador: perto da primeira vila ----
    const Village v0 = villages_[0];
    spawn_ = Vec3(v0.x, height(v0.x, v0.z), v0.z);
    for (int k = 0; k < 24; ++k) {
        float a = float(k) * 0.7f, d = 5.0f + float(k % 4) * 1.5f;
        float x = v0.x + std::cos(a) * d, z = v0.z + std::sin(a) * d;
        float h = height(x, z);
        if (h > 1.0f && isFree(x, z, 0.7f)) { spawn_ = Vec3(x, h, z); break; }
    }
}

}  // namespace br
