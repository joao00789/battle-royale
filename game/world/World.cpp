#include "world/World.h"
#include <algorithm>
#include <cmath>
#include <thread>
#include "math/Noise.h"
#include "vegetation/Scatter.h"
#include "water/WaterBodies.h"

namespace br {

namespace {
constexpr float kHalf = kWorldSize * 0.5f;
constexpr float kOccCell = 10.0f;
constexpr int kOccN = 132;
constexpr float kCasterCell = 16.0f;
constexpr int kCasterN = 84;

// Plataformas de construcao (terreno aplainado sob casas). Estado global porque World::height e estatica;
// e preenchido em World::generate e so lido depois disso.
std::vector<Pad> g_pads;

int gridIndex(float v, float cell, int n) {
    int i = static_cast<int>(std::floor((v + kHalf) / cell));
    return std::max(0, std::min(n - 1, i));
}
}  // namespace

float World::height(float x, float z) {
    float h = WaterBodies::get().carve(x, z, baseHeight(x, z));
    // varias plataformas podem se sobrepor: o nivel e uma media ponderada com peso w^8, entao a plataforma mais
    // proxima domina e o piso sob cada casa fica plano (antes uma casa vizinha "desfazia" a plataforma da outra)
    float num = 0.0f, den = 0.0f, wmax = 0.0f;
    for (const Pad& p : g_pads) {
        float dx = x - p.x, dz = z - p.z, d2 = dx * dx + dz * dz;
        if (d2 >= p.outer * p.outer) continue;
        float w = 1.0f - smoothstepf(p.inner, p.outer, std::sqrt(d2));
        float w2 = w * w, w4 = w2 * w2, w8 = w4 * w4;
        num += w8 * p.level; den += w8; wmax = std::max(wmax, w);
    }
    if (den > 0.0f) h = lerpf(h, num / den, wmax);
    return h;
}

// ------------------------------------------------------------------ grade de alturas
void World::buildHeightGrid() {
    grid_.assign(size_t(kGridN) * kGridN, 0.0f);
    unsigned nt = std::max(1u, std::min(4u, std::thread::hardware_concurrency()));
    auto work = [this](int j0, int j1) {
        for (int j = j0; j < j1; ++j)
            for (int i = 0; i < kGridN; ++i)
                grid_[size_t(j) * kGridN + i] = height(-kHalf + float(i) * kCell, -kHalf + float(j) * kCell);
    };
    std::vector<std::thread> threads;
    int rowsPer = (kGridN + int(nt) - 1) / int(nt);
    for (unsigned t = 0; t < nt; ++t) {
        int j0 = int(t) * rowsPer, j1 = std::min(kGridN, j0 + rowsPer);
        if (j0 < j1) threads.emplace_back(work, j0, j1);
    }
    for (std::thread& t : threads) t.join();
}

float World::terrainHeight(float x, float z) const {
    float gx = clampf((x + kHalf) / kCell, 0.0f, float(kGridCells) - 1e-3f);
    float gz = clampf((z + kHalf) / kCell, 0.0f, float(kGridCells) - 1e-3f);
    int i = int(gx), j = int(gz);
    float fx = gx - float(i), fz = gz - float(j);
    const float* g = grid_.data();
    float ha = g[size_t(j) * kGridN + i], hc = g[size_t(j) * kGridN + i + 1];
    float hb = g[size_t(j + 1) * kGridN + i], hd = g[size_t(j + 1) * kGridN + i + 1];
    // mesma divisao em triangulos da malha: (a,b,c) e (c,b,d), diagonal de c=(1,0) ate b=(0,1)
    if (fx + fz <= 1.0f) return ha + fx * (hc - ha) + fz * (hb - ha);
    return hd + (1.0f - fx) * (hb - hd) + (1.0f - fz) * (hc - hd);
}

float World::groundHeight(float x, float z, float y) const {
    float h = terrainHeight(x, z);
    for (const HouseInfo& hi : houses_) {
        float dx = x - hi.x, dz = z - hi.z;
        if (dx * dx + dz * dz > 170.0f) continue;
        float c = std::cos(hi.yaw), s = std::sin(hi.yaw);
        float lx = c * dx - s * dz, lz = s * dx + c * dz;
        if (houseFloor(hi.variant, lx, lz)) h = std::max(h, hi.y + kFloorTop);
        if (hi.variant == 3) {  // casa em L: escada externa e telhado andavel
            float st = lhouse::stairHeight(lx, lz);
            if (st > 0.0f) h = std::max(h, hi.y + st);
            if (y > hi.y + 2.4f && lhouse::onRoof(lx, lz)) h = std::max(h, hi.y + lhouse::kRoofTop);
        }
    }
    return h;
}

Vec3 World::normalAt(float x, float z) const {
    const float e = kCell;
    float dx = (terrainHeight(x + e, z) - terrainHeight(x - e, z)) / (2 * e);
    float dz = (terrainHeight(x, z + e) - terrainHeight(x, z - e)) / (2 * e);
    return normalize(Vec3(-dx, 1.0f, -dz));
}

float World::slopeAt(float x, float z) const {
    const float e = kCell;
    float dx = (terrainHeight(x + e, z) - terrainHeight(x - e, z)) / (2 * e);
    float dz = (terrainHeight(x, z + e) - terrainHeight(x, z - e)) / (2 * e);
    return std::sqrt(dx * dx + dz * dz);
}

// ------------------------------------------------------------------ cores e regioes
float World::forestAmount(float x, float z) const {
    return smoothstepf(0.45f, 0.62f, fbm(x * 0.016f + 50.0f, z * 0.016f + 80.0f, 3, 51));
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

float World::waterDistance(float x, float z, float h, float* levelOut) const {
    float lv = 0.0f;
    float fd = WaterBodies::get().freshDistance(x, z, &lv);
    float sea = h / 0.05f;  // aproximacao: praia com ~5% de inclinacao
    if (sea < fd) { lv = 0.0f; fd = sea; }
    if (levelOut) *levelOut = lv;
    return fd;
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
                float d2 = dx * dx + dz * dz;
                if (d2 >= c.r * c.r) continue;
                float d = std::sqrt(d2);
                sum += c.strength * (1.0f - smoothstepf(0.25f * c.r, c.r, d));
            }
        }
    }
    return std::min(sum, 1.0f);
}

// Paleta anime (inspirada em cenarios de animacao japonesa): verdes quentes e vivos, areia dourada, sombras azuladas.
Vec3 World::terrainColor(float x, float z, float h, float sl) const {
    float n = fbm(x * 0.07f, z * 0.07f, 3, 41);
    float n2 = fbm(x * 0.45f, z * 0.45f, 2, 43);
    const Vec3 sandDry(1.00f, 0.90f, 0.66f), sandWet(0.82f, 0.70f, 0.48f);
    const Vec3 grassA(0.52f, 0.80f, 0.24f), grassB(0.34f, 0.68f, 0.24f), grassC(0.80f, 0.88f, 0.30f), grassForest(0.22f, 0.52f, 0.26f);
    const Vec3 rock(0.60f, 0.57f, 0.58f), dirt(0.74f, 0.55f, 0.34f);

    float forest = forestAmount(x, z);
    Vec3 grass = lerp(lerp(grassB, grassA, smoothstepf(0.3f, 0.7f, n)), grassC, smoothstepf(0.6f, 0.85f, n2) * 0.5f);
    grass = lerp(grass, grassForest, forest * 0.55f);

    float fresh = WaterBodies::get().freshDistance(x, z);
    // areia: praia do mar (altura) e margens de lagos/rios (distancia da agua)
    float seaSand = 1.0f - smoothstepf(0.9f, 1.7f, h + (n - 0.5f) * 0.9f);
    float lakeSand = 1.0f - smoothstepf(1.0f, 5.0f + 3.0f * n, fresh);
    float sandAmt = std::max(seaSand, lakeSand);
    float wet = 1.0f - smoothstepf(0.0f, 1.8f + n, std::min(fresh, h / 0.05f));
    Vec3 sand = lerp(sandWet, sandDry, smoothstepf(0.0f, 0.6f, h));
    sand = lerp(sand, sandWet, wet * 0.8f);
    Vec3 c = lerp(grass, sand, sandAmt);
    c = lerp(c, rock, smoothstepf(0.5f, 0.85f, sl));
    c = lerp(c, rock * 0.9f, smoothstepf(26.0f, 34.0f, h) * 0.6f);

    float pf = pathFactor(x, z) * smoothstepf(0.4f, 0.9f, h);
    c = lerp(c, dirt * (0.92f + 0.16f * n2), pf * 0.9f);

    float sh = shadowAt(x, z);
    c = lerp(c, mul(c, Vec3(0.58f, 0.70f, 0.86f)), sh);
    return c;
}

// ------------------------------------------------------------------ ocupacao
bool World::isFree(float x, float z, float r) const {
    if (pathFactor(x, z) > 0.12f) return false;
    int ci = gridIndex(x, kOccCell, kOccN), cj = gridIndex(z, kOccCell, kOccN);
    // casas tem raio de ocupacao ~13-14 m (> celula de 10 m): a busca precisa cobrir r + o maior raio, senao casas vizinhas se sobrepoem
    const int n = std::min(4, int((r + 16.0f) / kOccCell) + 1);
    for (int dj = -n; dj <= n; ++dj) {
        for (int di = -n; di <= n; ++di) {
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

void World::addCaster(float x, float z, float r, float strength) { casters_.push_back({x, z, r, strength}); }

void World::buildCasterGrid() {
    casterGrid_.assign(kCasterN * kCasterN, {});
    for (size_t i = 0; i < casters_.size(); ++i)
        casterGrid_[gridIndex(casters_[i].z, kCasterCell, kCasterN) * kCasterN + gridIndex(casters_[i].x, kCasterCell, kCasterN)]
            .push_back(int(i));
}

void World::addProp(const Placement& p) { props_.push_back(p); }

// Terreno plano o suficiente para uma construcao (usa a funcao exata: ainda nao existe a grade)
bool World::isBuildable(float x, float z, float radius) const {
    float h = height(x, z);
    if (h < 2.0f || h > 8.5f) return false;
    if (WaterBodies::get().freshDistance(x, z) < radius + 8.0f) return false;
    float lo = h, hi = h;
    for (int i = 0; i < 8; ++i) {
        float a = 2.0f * kPi * float(i) / 8.0f;
        float hh = height(x + std::cos(a) * radius, z + std::sin(a) * radius);
        lo = std::min(lo, hh); hi = std::max(hi, hh);
    }
    return hi - lo < 1.5f;
}

// ------------------------------------------------------------------ vilas e casas
void World::placeVillagesAndHouses(uint32_t seed) {
    Rng rng(seed ^ 0x9e3779b9u);

    // vila inicial: ao lado do lago da area de demonstracao
    {
        float bx = demoCenter_.x + 62.0f, bz = demoCenter_.z - 18.0f;
        for (int a = 0; a < 400 && villages_.empty(); ++a) {
            float x = bx + rng.range(-40.0f, 40.0f), z = bz + rng.range(-50.0f, 50.0f);
            if (isBuildable(x, z, 16.0f)) villages_.push_back({x, z});
        }
    }
    for (int attempt = 0; attempt < 8000 && villages_.size() < 8; ++attempt) {
        float x = rng.range(-380.0f, 380.0f), z = rng.range(-380.0f, 380.0f);
        if (!isBuildable(x, z, 16.0f)) continue;
        bool ok = true;
        for (const Village& v : villages_) if (std::hypot(v.x - x, v.z - z) < 150.0f) ok = false;
        if (ok) villages_.push_back({x, z});
    }
    if (villages_.empty()) villages_.push_back({0.0f, 0.0f});

    // trilhas de terra: cada vila liga a mais proxima ainda nao ligada (curvas suaves)
    {
        std::vector<int> order = {0};
        std::vector<bool> used(villages_.size(), false);
        used[0] = true;
        for (size_t k = 1; k < villages_.size(); ++k) {
            const Village& cur = villages_[size_t(order.back())];
            int best = -1; float bd = 1e9f;
            for (size_t j = 0; j < villages_.size(); ++j)
                if (!used[j]) { float d = std::hypot(villages_[j].x - cur.x, villages_[j].z - cur.z); if (d < bd) { bd = d; best = int(j); } }
            used[size_t(best)] = true; order.push_back(best);
        }
        for (size_t i = 0; i + 1 < order.size(); ++i) {
            const Village a = villages_[size_t(order[i])], b = villages_[size_t(order[i + 1])];
            float dx = b.x - a.x, dz = b.z - a.z, len = std::sqrt(dx * dx + dz * dz) + 1e-6f;
            float px = -dz / len, pz = dx / len;
            float amp = rng.range(5.0f, 12.0f), phase = rng.range(0.0f, 6.28f);
            const int segs = std::max(12, int(len / 12.0f));
            float prevX = a.x, prevZ = a.z;
            for (int s = 1; s <= segs; ++s) {
                float t = float(s) / float(segs);
                float off = std::sin(t * 2.0f * kPi + phase) * amp * std::sin(t * kPi);
                float cx = a.x + dx * t + px * off, cz = a.z + dz * t + pz * off;
                paths_.push_back({prevX, prevZ, cx, cz});
                prevX = cx; prevZ = cz;
            }
        }
    }

    // casas: terreno aplainado sob cada uma (plataforma), porta aberta virada para o centro da vila
    for (const Village& v : villages_) {
        int want = 6 + rng.rangeInt(0, 3), placed = 0;
        for (int attempt = 0; attempt < 1500 && placed < want; ++attempt) {
            float ang = rng.range(0.0f, 2.0f * kPi), rad = rng.range(10.0f, 46.0f);
            float x = v.x + std::cos(ang) * rad, z = v.z + std::sin(ang) * rad;
            int variant = rng.uniform() < 0.45f ? 3 : rng.rangeInt(0, 2);  // ~45% das casas sao em L
            const HouseSpec& sp = kHouses[variant];
            float corner = std::hypot(sp.hw, sp.hd);
            float footprint = corner + 3.2f;
            if (!isBuildable(x, z, footprint + 3.0f)) continue;
            if (!isFree(x, z, footprint)) continue;
            float yaw = std::atan2(v.x - x, v.z - z) + rng.range(-0.35f, 0.35f);
            float level = height(x, z);
            // nivel = media de cinco pontos (centro e quatro cantos): a plataforma fica no meio do terreno
            float c = std::cos(yaw), s = std::sin(yaw), sum = level;
            for (int sx = -1; sx <= 1; sx += 2)
                for (int sz = -1; sz <= 1; sz += 2) {
                    float lx = sp.hw * float(sx), lz = sp.hd * float(sz);
                    sum += height(x + c * lx + s * lz, z - s * lx + c * lz);
                }
            level = sum / 5.0f;
            g_pads.push_back({x, z, corner + 1.8f, corner + 5.0f, level});

            houses_.push_back({x, z, level, yaw, variant});
            props_.push_back({kHouse, variant, Vec3(x, level, z), yaw, 1.0f, Vec3(1, 1, 1)});
            auto wall = [&](float lcx, float lcz, float hx, float hz, float yLo = -0.5f, float yHi = -1e9f) {
                float top = (variant == 3) ? 3.40f : sp.wallH + 2.0f;  // casa em L: paredes terminam logo abaixo do telhado andavel
                boxes_.push_back({x + c * lcx + s * lcz, z - s * lcx + c * lcz, hx, hz, yaw, level + yLo, level + (yHi > -1e8f ? yHi : top)});
            };
            const float T = kWallT, dw = sp.doorW * 0.5f;
            if (variant == 3) {
                for (const lhouse::Box& bx : lhouse::geom().coll)
                    wall((bx.x0 + bx.x1) * 0.5f, (bx.z0 + bx.z1) * 0.5f, (bx.x1 - bx.x0) * 0.5f, (bx.z1 - bx.z0) * 0.5f);
                for (const lhouse::Box& bx : lhouse::parapet())   // mureta do telhado
                    wall((bx.x0 + bx.x1) * 0.5f, (bx.z0 + bx.z1) * 0.5f, (bx.x1 - bx.x0) * 0.5f, (bx.z1 - bx.z0) * 0.5f, bx.y0, bx.y1);
                for (const lhouse::Box& bx : lhouse::roomWalls())  // quartinho do telhado
                    wall((bx.x0 + bx.x1) * 0.5f, (bx.z0 + bx.z1) * 0.5f, (bx.x1 - bx.x0) * 0.5f, (bx.z1 - bx.z0) * 0.5f, lhouse::kRoofTop + bx.y0, lhouse::kRoofTop + bx.y1);
            } else {
                wall(0.0f, -sp.hd + T * 0.5f, sp.hw, T * 0.5f);                                     // fundo
                wall(-sp.hw + T * 0.5f, 0.0f, T * 0.5f, sp.hd);                                     // esquerda
                wall(sp.hw - T * 0.5f, 0.0f, T * 0.5f, sp.hd);                                      // direita
                wall(-(sp.hw + dw) * 0.5f, sp.hd - T * 0.5f, (sp.hw - dw) * 0.5f, T * 0.5f);        // frente, esquerda da porta
                wall((sp.hw + dw) * 0.5f, sp.hd - T * 0.5f, (sp.hw - dw) * 0.5f, T * 0.5f);         // frente, direita da porta
            }
            for (int li = 0; li < kLootPerHouse; ++li) {                                        // caixas/prateleiras de loot
                float lx, lz;
                houseLootLocal(variant, li, lx, lz);
                float wx = x + c * lx + s * lz, wz = z - s * lx + c * lz;
                boxes_.push_back({wx, wz, 0.38f, 0.38f, yaw, level, level + 0.95f});
                loot_.push_back({Vec3(wx, level + kFloorTop + 1.0f, wz), int(houses_.size()) - 1});
            }
            addOcc(x, z, footprint);
            addCaster(x, z, corner + 3.0f, 0.45f);
            ++placed;
        }
    }
}

void World::placeSpawn() {
    // nasce na area de demonstracao, de frente para o lago
    float lakeX = WaterBodies::get().lakes()[0].x, lakeZ = WaterBodies::get().lakes()[0].z;
    spawn_ = Vec3(demoCenter_.x + 6.0f, groundHeight(demoCenter_.x + 6.0f, demoCenter_.z), demoCenter_.z);
    for (int k = 0; k < 60; ++k) {
        float a = float(k) * 0.9f, d = 3.0f + float(k % 6) * 1.6f;
        float x = demoCenter_.x + 6.0f + std::cos(a) * d, z = demoCenter_.z + std::sin(a) * d;
        float h = groundHeight(x, z);
        if (h > 1.8f && isFree(x, z, 0.9f) && waterDistance(x, z, h) > 6.0f) { spawn_ = Vec3(x, h, z); break; }
    }
    spawnYaw_ = std::atan2(lakeX - spawn_.x, lakeZ - spawn_.z);
}

// ------------------------------------------------------------------ geracao
void World::generate(uint32_t seed, const VegetationConfig& cfg) {
    props_.clear(); circles_.clear(); boxes_.clear(); paths_.clear();
    villages_.clear(); houses_.clear(); loot_.clear(); occ_.clear(); casters_.clear();
    g_pads.clear();
    cfg_ = cfg;
    occGrid_.assign(kOccN * kOccN, {});
    casterGrid_.clear();

    // centro da vitrine: margem leste do primeiro lago (onde o chao ja e firme)
    {
        const LakeDef& l = WaterBodies::get().lakes()[0];
        float x = l.x + l.radius * 0.8f;
        while (x < l.x + l.radius * 2.5f && WaterBodies::get().freshDistance(x, l.z) < 16.0f) x += 1.0f;
        demoCenter_ = Vec3(x + 6.0f, 0.0f, l.z);
    }

    placeVillagesAndHouses(seed);  // plataformas ficam prontas antes da grade
    buildHeightGrid();
    demoCenter_.y = terrainHeight(demoCenter_.x, demoCenter_.z);
    for (Placement& p : props_)  // casas ja tem y = nivel da plataforma
        (void)p;

    placeSpawn();
    placeDemoArea(*this, demoCenter_, WaterBodies::get().lakes()[0].x, WaterBodies::get().lakes()[0].z, seed);
    scatterVegetation(*this, seed);
    buildCasterGrid();  // a partir daqui a cor do chao ja considera sombras de objetos
    buildColliderGrid();
}

namespace {
constexpr float kColCell = 16.0f;
constexpr int kColN = int(kWorldSize / kColCell) + 2;
int colIndex(float v) { return int(std::floor((v + kWorldSize * 0.5f) / kColCell)); }
}  // namespace

void World::buildColliderGrid() {
    cellCircles_.assign(size_t(kColN) * kColN, {});
    cellBoxes_.assign(size_t(kColN) * kColN, {});
    auto reg = [&](std::vector<std::vector<int>>& g, float x, float z, float r, int id) {
        r += 1.0f;
        int i0 = std::max(0, colIndex(x - r)), i1 = std::min(kColN - 1, colIndex(x + r));
        int j0 = std::max(0, colIndex(z - r)), j1 = std::min(kColN - 1, colIndex(z + r));
        for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) g[size_t(j) * kColN + i].push_back(id);
    };
    for (size_t i = 0; i < circles_.size(); ++i) reg(cellCircles_, circles_[i].x, circles_[i].z, circles_[i].r, int(i));
    for (size_t i = 0; i < boxes_.size(); ++i) reg(cellBoxes_, boxes_[i].x, boxes_[i].z, std::sqrt(boxes_[i].hx * boxes_[i].hx + boxes_[i].hz * boxes_[i].hz), int(i));
}

const std::vector<int>& World::cellList(const std::vector<std::vector<int>>& g, float x, float z) const {
    static const std::vector<int> kEmpty;
    int i = colIndex(x), j = colIndex(z);
    if (i < 0 || j < 0 || i >= kColN || j >= kColN || g.empty()) return kEmpty;
    return g[size_t(j) * kColN + i];
}

}  // namespace br
