#include "world/World.h"
#include <algorithm>
#include <cmath>
#include "assets/ProceduralModels.h"
#include "math/Noise.h"
#include "world/MapEdit.h"

namespace br {

namespace {
constexpr float kHalf = World::kSize * 0.5f;
constexpr float kS = World::kScale;
constexpr float kOccCell = 10.0f;
constexpr int kOccN = int(World::kSize / kOccCell) + 2;
constexpr float kCasterCell = 16.0f;
constexpr int kCasterN = int(World::kSize / kCasterCell) + 2;

int gridIndex(float v, float cell, int n) {
    int i = static_cast<int>(std::floor((v + kHalf) / cell));
    return std::max(0, std::min(n - 1, i));
}

// ---- Plataformas planas sob as casas (o piso interno precisa ficar na altura do chao) ----
struct Pad { float x, z, c, s, hx, hz, h; };
constexpr float kPadCell = 32.0f;
constexpr int kPadN = int(World::kSize / kPadCell) + 2;
constexpr float kPadBlend = 3.0f;
std::vector<Pad> g_pads;
std::vector<std::vector<int>> g_padGrid;

void clearPads() {
    g_pads.clear();
    g_padGrid.assign(size_t(kPadN) * kPadN, {});
}

void addPad(float x, float z, float yaw, float hx, float hz, float h) {
    g_pads.push_back({x, z, std::cos(yaw), std::sin(yaw), hx, hz, h});
    const float R = std::sqrt(hx * hx + hz * hz) + kPadBlend;
    int i0 = gridIndex(x - R, kPadCell, kPadN), i1 = gridIndex(x + R, kPadCell, kPadN);
    int j0 = gridIndex(z - R, kPadCell, kPadN), j1 = gridIndex(z + R, kPadCell, kPadN);
    for (int j = j0; j <= j1; ++j)
        for (int i = i0; i <= i1; ++i) g_padGrid[size_t(j) * kPadN + i].push_back(int(g_pads.size()) - 1);
}

float applyPads(float x, float z, float h) {
    if (g_padGrid.empty()) return h;
    const std::vector<int>& cell = g_padGrid[size_t(gridIndex(z, kPadCell, kPadN)) * kPadN + gridIndex(x, kPadCell, kPadN)];
    for (int idx : cell) {
        const Pad& p = g_pads[idx];
        float dx = x - p.x, dz = z - p.z;
        float lx = p.c * dx - p.s * dz, lz = p.s * dx + p.c * dz;
        float qx = std::max(std::fabs(lx) - p.hx, 0.0f), qz = std::max(std::fabs(lz) - p.hz, 0.0f);
        float d = std::sqrt(qx * qx + qz * qz);
        float w = 1.0f - smoothstepf(0.0f, kPadBlend, d);
        if (w > 0.0f) h = lerpf(h, p.h, w);
    }
    return h;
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

float World::baseHeight(float x, float z) {
    float d = std::sqrt(x * x + z * z) / (230.0f * kS);
    float n1 = fbm(x * 0.008f / kS + 10.0f, z * 0.008f / kS - 5.0f, 3, 11);
    float shape = d + (n1 - 0.5f) * 0.55f;
    float s = 1.0f - shape;  // positivo = terra firme
    if (s < 0.0f) return -7.0f * smoothstepf(0.0f, 0.5f, -s);
    float base = 3.5f * smoothstepf(0.0f, 0.5f, s);
    float hills = std::max(0.0f, fbm(x * 0.012f / kS + 3.0f, z * 0.012f / kS + 7.0f, 4, 23) - 0.47f) * 42.0f *
                  smoothstepf(0.15f, 0.5f, s);
    float detail = (fbm(x * 0.05f, z * 0.05f, 3, 31) - 0.5f) * 1.6f * smoothstepf(0.05f, 0.2f, s);
    return base + hills + detail;
}

float World::height(float x, float z) {
    return applyPads(x, z, baseHeight(x, z) + mapedit::heightDelta(x, z));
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
    const Vec3 sandDry(0.92f, 0.80f, 0.58f), sandWet(0.74f, 0.62f, 0.44f);
    const Vec3 grassA(0.44f, 0.80f, 0.22f), grassB(0.20f, 0.62f, 0.30f), grassC(0.80f, 0.88f, 0.30f);
    const Vec3 rock(0.56f, 0.53f, 0.52f), dirt(0.64f, 0.48f, 0.32f);

    Vec3 grass = lerp(lerp(grassB, grassA, smoothstepf(0.3f, 0.7f, n)), grassC, smoothstepf(0.62f, 0.85f, n2) * 0.45f);
    Vec3 sand = lerp(sandWet, sandDry, smoothstepf(0.0f, 0.6f, h));
    float sandAmt = 1.0f - smoothstepf(0.9f, 1.7f, h + (n - 0.5f) * 0.9f);
    Vec3 c = lerp(grass, sand, sandAmt);
    c = lerp(c, rock, smoothstepf(0.5f, 0.85f, sl));
    c = lerp(c, rock * 0.9f, smoothstepf(10.0f, 14.0f, h) * 0.6f);

    float pf = pathFactor(x, z) * smoothstepf(0.4f, 0.9f, h);
    c = lerp(c, dirt * (0.92f + 0.16f * n2), pf * 0.9f);

    if (int pt = mapedit::paintAt(x, z)) {  // cor pintada no painel debug
        c = pt == 1 ? grass : pt == 2 ? sand : pt == 3 ? rock : dirt * (0.92f + 0.16f * n2);
    }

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

void World::clipCamera(const Vec3& target, Vec3& cam) const {
    const float margin = 0.30f;
    float dxw = cam.x - target.x, dzw = cam.z - target.z;
    float len = std::sqrt(dxw * dxw + dzw * dzw + (cam.y - target.y) * (cam.y - target.y));
    if (len < 1e-4f) return;
    float bestT = 1.0f;
    for (const BoxCollider& b : boxes_) {
        float cx = b.x - target.x, cz = b.z - target.z;
        if (cx * cx + cz * cz > (len + 8.0f) * (len + 8.0f)) continue;
        if (target.y < b.y0 || target.y > b.y1) continue;
        float c = std::cos(b.yaw), s = std::sin(b.yaw);
        auto toLocal = [&](float wx, float wz, float& lx, float& lz) {
            float dx = wx - b.x, dz = wz - b.z;
            lx = c * dx - s * dz; lz = s * dx + c * dz;
        };
        float ax, az, bx, bz;
        toLocal(target.x, target.z, ax, az);
        toLocal(cam.x, cam.z, bx, bz);
        float hx = b.hx + margin, hz = b.hz + margin;
        if (std::fabs(ax) < hx && std::fabs(az) < hz) continue;  // alvo ja "dentro": ignora
        float t0 = 0.0f, t1 = 1.0f;
        const float o[2] = {ax, az}, d[2] = {bx - ax, bz - az}, h[2] = {hx, hz};
        bool hit = true;
        for (int k = 0; k < 2 && hit; ++k) {
            if (std::fabs(d[k]) < 1e-6f) { if (std::fabs(o[k]) > h[k]) hit = false; continue; }
            float ta = (-h[k] - o[k]) / d[k], tb = (h[k] - o[k]) / d[k];
            if (ta > tb) std::swap(ta, tb);
            t0 = std::max(t0, ta); t1 = std::min(t1, tb);
            if (t0 > t1) hit = false;
        }
        if (hit && t0 < bestT) bestT = t0;
    }
    // copas das arvores: a camera para na borda da copa em vez de entrar nela (tela toda verde)
    for (const Canopy& c : canopies_) {
        float ox = target.x - c.x, oy = target.y - c.y, oz = target.z - c.z;
        float dx = cam.x - target.x, dy = cam.y - target.y, dz = cam.z - target.z;
        float a = dx * dx + dy * dy + dz * dz;
        float bq = ox * dx + oy * dy + oz * dz;
        float cq = ox * ox + oy * oy + oz * oz - c.r * c.r;
        if (cq <= 0.0f) continue;                       // alvo ja dentro da esfera: ignora
        float disc = bq * bq - a * cq;
        if (disc < 0.0f) continue;
        float t = (-bq - std::sqrt(disc)) / a;
        if (t > 0.0f && t < bestT) bestT = t;
    }
    if (bestT < 1.0f) {
        float t = std::max(bestT - 0.02f, 0.9f / len);  // nunca mais perto que ~0,9 m do jogador
        t = std::min(t, bestT);
        cam = Vec3(target.x + (cam.x - target.x) * t, target.y + (cam.y - target.y) * t, target.z + (cam.z - target.z) * t);
    }
}

void World::generate(uint32_t seed) {
    props_.clear(); circles_.clear(); boxes_.clear(); paths_.clear();
    villages_.clear(); lootSpots_.clear(); canopies_.clear(); occ_.clear(); casters_.clear();
    occGrid_.assign(size_t(kOccN) * kOccN, {});
    casterGrid_.clear();
    clearPads();
    Rng rng(seed);

    // ---- Vilas ----
    const int kVillages = 9;
    for (int attempt = 0; attempt < 16000 && int(villages_.size()) < kVillages; ++attempt) {
        float x = rng.range(-210.0f * kS, 210.0f * kS), z = rng.range(-210.0f * kS, 210.0f * kS);
        if (!isBuildable(x, z, 14.0f)) continue;
        bool far = true;
        for (const Village& v : villages_)
            if (std::hypot(v.x - x, v.z - z) < 110.0f) far = false;
        if (far) villages_.push_back({x, z});
    }
    if (villages_.empty()) villages_.push_back({0.0f, 0.0f});
    // ordena por vizinho mais proximo (trilhas mais curtas e naturais)
    for (size_t i = 0; i + 1 < villages_.size(); ++i) {
        size_t best = i + 1;
        float bd = 1e18f;
        for (size_t j = i + 1; j < villages_.size(); ++j) {
            float d = std::hypot(villages_[j].x - villages_[i].x, villages_[j].z - villages_[i].z);
            if (d < bd) { bd = d; best = j; }
        }
        std::swap(villages_[i + 1], villages_[best]);
    }

    // ---- Trilhas de terra ligando as vilas (com curvas suaves) ----
    for (size_t i = 0; i + 1 < villages_.size(); ++i) {
        const Village a = villages_[i], b = villages_[i + 1];
        float dx = b.x - a.x, dz = b.z - a.z, len = std::sqrt(dx * dx + dz * dz) + 1e-6f;
        float px = -dz / len, pz = dx / len;  // perpendicular
        float amp = rng.range(4.0f, 9.0f) * 1.5f, phase = rng.range(0.0f, 6.28f);
        const int segs = 24;
        float prevX = a.x, prevZ = a.z;
        for (int s = 1; s <= segs; ++s) {
            float t = float(s) / float(segs);
            float off = std::sin(t * 2.0f * kPi + phase) * amp * std::sin(t * kPi);
            float cx = a.x + dx * t + px * off, cz = a.z + dz * t + pz * off;
            paths_.push_back({prevX, prevZ, cx, cz});
            prevX = cx; prevZ = cz;
        }
    }

    // ---- Casas (ocas, sem porta: o jogador entra pelo vao da frente para coletar armas e equipamentos) ----
    for (const Village& v : villages_) {
        int want = 6 + rng.rangeInt(0, 3), placed = 0;
        for (int attempt = 0; attempt < 500 && placed < want; ++attempt) {
            float ang = rng.range(0.0f, 2.0f * kPi), rad = rng.range(8.0f, 28.0f);
            float x = v.x + std::cos(ang) * rad, z = v.z + std::sin(ang) * rad;
            int variant = rng.rangeInt(0, 2);
            float hw = kHouseHalfW[variant], hd = kHouseHalfD[variant];
            float footprint = std::max(hw, hd) + 2.6f;  // folga p/ plataforma plana + rampa de 3 m sem tocar na casa vizinha
            if (!isBuildable(x, z, footprint)) continue;
            if (!isFree(x, z, footprint)) continue;
            float yaw = std::atan2(v.x - x, v.z - z) + rng.range(-0.35f, 0.35f);
            float c = std::cos(yaw), s = std::sin(yaw);
            // chao plano sob a casa: o piso interno fica 5 cm acima do terreno
            const float H = baseHeight(x, z);
            addPad(x, z, yaw, hw + 1.0f, hd + 1.4f, H);
            const float originY = H + 0.05f - kHouseFloorY;
            props_.push_back({kHouse, variant, Vec3(x, originY, z), yaw, 1.0f, Vec3(1, 1, 1)});

            // paredes (4 lados; a frente tem um vao livre no meio)
            const float t = kHouseWallT, dw = kHouseDoorHalfW;
            const float y0 = H - 1.0f, y1 = H + kHouseWall[variant] + 4.0f;
            struct Seg { float cx, cz, hx, hz; };
            const Seg segs[5] = {
                {0.0f, -hd + t * 0.5f, hw, t * 0.5f},                               // fundo
                {-hw + t * 0.5f, 0.0f, t * 0.5f, hd},                               // esquerda
                {hw - t * 0.5f, 0.0f, t * 0.5f, hd},                                // direita
                {-(hw + dw) * 0.5f, hd - t * 0.5f, (hw - dw) * 0.5f, t * 0.5f},     // frente, lado esquerdo do vao
                {(hw + dw) * 0.5f, hd - t * 0.5f, (hw - dw) * 0.5f, t * 0.5f}};     // frente, lado direito do vao
            for (const Seg& sg : segs)
                boxes_.push_back({x + c * sg.cx + s * sg.cz, z - s * sg.cx + c * sg.cz, sg.hx, sg.hz, yaw, y0, y1});
            for (const models::LocalPoint& lp : models::houseLootSpots(variant))
                lootSpots_.push_back({Vec3(x + c * lp.x + s * lp.z, H + 0.05f, z - s * lp.x + c * lp.z), int(props_.size()) - 1});

            addOcc(x, z, footprint);
            addCaster(x, z, std::max(hw, hd) + 2.6f, 0.45f);
            ++placed;
        }
    }

    // ---- Arvores (floresta) ----
    int trees = 0;
    const int treeTarget = int(420.0f * kS * kS * 0.95f);
    for (int attempt = 0; attempt < treeTarget * 48 && trees < treeTarget; ++attempt) {
        float x = rng.range(-260.0f * kS, 260.0f * kS), z = rng.range(-260.0f * kS, 260.0f * kS);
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
        canopies_.push_back({x, h + 5.6f * sc, z, 3.1f * sc});
        addOcc(x, z, 1.7f * sc);
        addCaster(x, z, 3.0f * sc, 0.32f);
        ++trees;
    }

    // ---- Palmeiras na praia ----
    int palms = 0;
    const int palmTarget = int(90.0f * kS * 1.3f);
    for (int attempt = 0; attempt < palmTarget * 90 && palms < palmTarget; ++attempt) {
        float x = rng.range(-290.0f * kS, 290.0f * kS), z = rng.range(-290.0f * kS, 290.0f * kS);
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

    // ---- Pedras (colisao ajustada ao formato real de cada modelo) ----
    static const float rockRadius[4] = {1.0f, 1.3f, 0.8f, 1.7f};
    int rocks = 0;
    const int rockTarget = int(180.0f * kS * kS * 0.9f);
    for (int attempt = 0; attempt < rockTarget * 50 && rocks < rockTarget; ++attempt) {
        float x = rng.range(-290.0f * kS, 290.0f * kS), z = rng.range(-290.0f * kS, 290.0f * kS);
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
        {
            const float cy = std::cos(yaw), sy = std::sin(yaw), baseY = h - 0.12f * sc;
            for (const models::LocalCircle& lc : models::rockColliders(variant)) {
                float ox = lc.x * sc, oz = lc.z * sc;  // modelo -> mundo: escala, depois rotacao em Y
                circles_.push_back({x + cy * ox + sy * oz, z - sy * ox + cy * oz, lc.r * sc, h - 1.0f, baseY + lc.top * sc});
            }
        }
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

    // ---- Troncos caidos (so em floresta, terreno quase plano) ----
    int logs = 0;
    const int logTarget = int(40.0f * kS * kS);
    for (int attempt = 0; attempt < logTarget * 80 && logs < logTarget; ++attempt) {
        float x = rng.range(-250.0f * kS, 250.0f * kS), z = rng.range(-250.0f * kS, 250.0f * kS);
        float h = height(x, z);
        if (h < 2.2f || h > 11.0f || slope(x, z) > 0.18f) continue;
        float f = fbm(x * 0.018f + 50.0f, z * 0.018f + 80.0f, 3, 51);
        if (f < 0.5f) continue;
        float sc = rng.range(0.9f, 1.3f);
        if (!isFree(x, z, 2.1f * sc)) continue;
        int variant = rng.rangeInt(0, 1);
        float yaw = rng.range(0.0f, 2.0f * kPi);
        addProp(kLog, variant, x, z, 0.0f, yaw, sc, Vec3(1, 1, 1));
        {
            const float cy = std::cos(yaw), sy = std::sin(yaw);
            for (const models::LocalCircle& lc : models::logColliders(variant)) {
                float ox = lc.x * sc, oz = lc.z * sc;
                circles_.push_back({x + cy * ox + sy * oz, z - sy * ox + cy * oz, lc.r * sc, h - 1.0f, h + lc.top * sc});
            }
        }
        addOcc(x, z, 2.1f * sc);
        addCaster(x, z, 2.2f * sc, 0.15f);
        ++logs;
    }

    // ---- Arbustos, samambaias e cogumelos junto das arvores ----
    size_t treeCount = props_.size();
    for (size_t i = 0; i < treeCount; ++i) {
        if (props_[i].category != kTree) continue;
        if (rng.uniform() < 0.45f) {
            float a = rng.range(0.0f, 2.0f * kPi), d = rng.range(2.4f, 3.8f);
            float x = props_[i].pos.x + std::cos(a) * d, z = props_[i].pos.z + std::sin(a) * d;
            if (height(x, z) >= 1.6f && isFree(x, z, 0.8f)) {
                float sc = rng.range(0.8f, 1.3f);
                addProp(kBush, rng.uniform() < 0.25f ? 1 : 0, x, z, -0.05f, rng.range(0.0f, 6.28f), sc, Vec3(1, 1, 1));
                addOcc(x, z, 0.8f);
            }
        }
        if (rng.uniform() < 0.55f) {
            int n = rng.rangeInt(1, 2);
            for (int k = 0; k < n; ++k) {
                float a = rng.range(0.0f, 2.0f * kPi), d = rng.range(1.6f, 3.6f);
                float x = props_[i].pos.x + std::cos(a) * d, z = props_[i].pos.z + std::sin(a) * d;
                if (height(x, z) < 1.6f || !isFree(x, z, 0.5f)) continue;
                addProp(kFern, rng.uniform() < 0.5f ? 1 : 0, x, z, -0.03f, rng.range(0.0f, 6.28f), rng.range(0.8f, 1.35f), Vec3(1, 1, 1));
            }
        }
        if (rng.uniform() < 0.20f) {
            float a = rng.range(0.0f, 2.0f * kPi), d = rng.range(1.0f, 2.2f);
            float x = props_[i].pos.x + std::cos(a) * d, z = props_[i].pos.z + std::sin(a) * d;
            if (height(x, z) >= 1.6f && isFree(x, z, 0.3f))
                addProp(kMushroom, rng.uniform() < 0.5f ? 1 : 0, x, z, -0.02f, rng.range(0.0f, 6.28f), rng.range(0.9f, 1.5f), Vec3(1, 1, 1));
        }
    }
    {
        int bushes = 0;
        const int bushTarget = int(120.0f * kS * kS);
        for (int attempt = 0; attempt < bushTarget * 25 && bushes < bushTarget; ++attempt) {
            float x = rng.range(-250.0f * kS, 250.0f * kS), z = rng.range(-250.0f * kS, 250.0f * kS);
            float h = height(x, z);
            if (h < 1.8f || h > 10.0f || slope(x, z) > 0.45f || !isFree(x, z, 0.9f)) continue;
            addProp(kBush, rng.uniform() < 0.3f ? 1 : 0, x, z, -0.05f, rng.range(0.0f, 6.28f), rng.range(0.8f, 1.4f), Vec3(1, 1, 1));
            addOcc(x, z, 0.9f);
            ++bushes;
        }
    }

    buildCasterGrid();  // a partir daqui a cor do chao ja considera sombras de objetos

    // ---- Flores em manchas ----
    for (int patch = 0, made = 0; patch < 600 * int(kS * kS) && made < int(50.0f * kS * kS); ++patch) {
        float cx = rng.range(-240.0f * kS, 240.0f * kS), cz = rng.range(-240.0f * kS, 240.0f * kS);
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
    const int grassCap = int(15000.0f * kS * kS * 1.3f);
    for (float gx = -260.0f * kS; gx < 260.0f * kS && grass < grassCap; gx += 1.8f) {
        for (float gz = -260.0f * kS; gz < 260.0f * kS && grass < grassCap; gz += 1.8f) {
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
