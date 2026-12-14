#include "world/HouseSpec.h"
#include "vegetation/Scatter.h"
#include <algorithm>
#include <cmath>
#include "assets/ProceduralModels.h"
#include "math/Noise.h"
#include "water/WaterBodies.h"

namespace br {

namespace {

constexpr float kLimit = 450.0f;  // a ilha cabe em +-450 m; fora disso e so mar

Vec3 randTint(Rng& rng, float amt) {
    float t = rng.range(1.0f - amt, 1.0f + amt);
    return Vec3(t * rng.range(0.97f, 1.03f), t, t * rng.range(0.95f, 1.05f));
}

// Coloca um objeto no mundo: altura da grade, orientacao pela inclinacao, colisores derivados da malha e ocupacao.
// Devolve false se nao coube (ocupado, na agua...). Os colisores seguem exatamente a malha do modelo.
bool placeObject(World& w, Rng& rng, int cat, int var, float x, float z, float scale, float yaw = -1.0f, bool force = false) {
    float h = w.terrainHeight(x, z);
    float level = 0.0f;
    float wd = w.waterDistance(x, z, h, &level);
    // nunca dentro (ou colado) na planta de uma casa, nem quando o objeto e "forcado" (vitrine da demo)
    for (const HouseInfo& hi : w.houses()) {
        float dx = x - hi.x, dz = z - hi.z, c = std::cos(hi.yaw), sn = std::sin(hi.yaw);
        float lx = c * dx - sn * dz, lz = sn * dx + c * dz;
        if (std::fabs(lx) < kHouses[hi.variant].hw + 1.2f && std::fabs(lz) < kHouses[hi.variant].hd + 1.2f) return false;
    }
    Vec3 n = w.normalAt(x, z);
    if (yaw < 0.0f) yaw = rng.range(0.0f, 2.0f * kPi);
    Placement p;
    p.category = cat; p.variant = var; p.yaw = yaw; p.scale = scale;
    p.tint = Vec3(1, 1, 1);
    p.up = Vec3(0, 1, 0);
    p.squash = 1.0f;
    float yOff = 0.0f;
    float occR = 0.0f;

    switch (cat) {
        case kTree: {
            if (wd < 3.0f && !force) return false;
            p.tint = randTint(rng, 0.08f);
            p.squash = rng.range(0.92f, 1.12f);
            yOff = -0.12f;
            occR = (var == 1 ? 1.8f : 2.6f) * scale;
            float tr = models::treeTrunkRadius(var) * scale;
            if (!force && !w.isFree(x, z, occR)) return false;
            w.addCircle({x, z, tr, h - 1.0f, h + 14.0f});
            w.addCaster(x, z, 3.2f * scale, 0.32f);
            break;
        }
        case kPalm: {
            if (wd < 1.0f && !force) return false;
            occR = 2.2f;
            if (!force && !w.isFree(x, z, occR)) return false;
            yOff = -0.1f;
            w.addCircle({x, z, 0.4f * scale, h - 1.0f, h + 9.0f});
            w.addCaster(x, z, 2.0f * scale, 0.2f);
            break;
        }
        case kRock: {
            const auto& cols = models::rockColliders(var);
            float maxR = 0.0f;
            for (const auto& c : cols) maxR = std::max(maxR, std::hypot(c.x, c.z) + c.r);
            occR = maxR * scale;
            if (!force && !w.isFree(x, z, occR)) return false;
            yOff = (var == 6 ? -0.18f : -0.1f) * scale;
            float tone = rng.range(0.92f, 1.08f);
            p.tint = Vec3(tone, tone, tone);
            p.up = normalize(lerp(Vec3(0, 1, 0), n, 0.55f));
            const float cy = std::cos(yaw), sy = std::sin(yaw);
            for (const auto& c : cols) {
                float top = (c.top + yOff / std::max(scale, 0.01f)) * scale;
                if (top < 0.42f) continue;  // pedrinhas baixas: o jogador passa por cima
                float wx = x + (cy * c.x + sy * c.z) * scale, wz = z + (-sy * c.x + cy * c.z) * scale;
                w.addCircle({wx, wz, c.r * scale, h - 1.0f, h + yOff + c.top * scale});
            }
            w.addCaster(x, z, occR * 1.5f, 0.3f);
            break;
        }
        case kLog: {
            auto d = models::logDims(var);
            occR = d.halfLen * scale * 0.9f;
            if (!force && !w.isFree(x, z, occR)) return false;
            p.up = normalize(lerp(Vec3(0, 1, 0), n, 0.85f));
            yOff = -0.02f;
            w.addBox({x, z, d.halfLen * scale, d.radius * scale, yaw, h - 0.5f, h + d.radius * 2.0f * scale * 0.95f});
            w.addCaster(x, z, d.halfLen * scale, 0.22f);
            break;
        }
        case kBush: {
            occR = 0.9f * scale;
            if (wd < 1.5f && !force) return false;
            if (!force && !w.isFree(x, z, occR)) return false;
            p.tint = randTint(rng, 0.07f);
            yOff = -0.05f;
            break;
        }
        case kReed:
            if (var == 1) { yOff = 0.0f; }
            break;
        default:
            if (!force && !w.isFree(x, z, 0.05f)) return false;
            p.tint = randTint(rng, 0.06f);
            break;
    }
    if (occR > 0.0f) w.addOcc(x, z, occR);
    p.pos = Vec3(x, h + yOff, z);
    w.addProp(p);
    return true;
}

}  // namespace

void scatterVegetation(World& w, uint32_t seed) {
    Rng rng(seed * 2654435761u + 17u);
    const VegetationConfig& cfg = w.config();
    auto M = [&](float VegetationConfig::*g, float DensityZone::*z, float x, float zz) { return cfg.at(g, z, x, zz); };
    struct Pt { float x, z; };

    // ---------------- arvores (florestas) ----------------
    std::vector<Pt> trees;
    {
        // 0 redonda, 1 pinheiro, 2 rosa (cerejeira), 3 salgueiro (este ultimo so perto da agua, abaixo)
        static const float wgt[4] = {0.42f, 0.32f, 0.16f, 0.10f};
        static const float smin[4] = {0.80f, 0.80f, 0.80f, 0.80f};
        static const float smax[4] = {1.10f, 1.15f, 1.05f, 1.05f};
        int placed = 0;
        for (int a = 0; a < 90000 && placed < 2400; ++a) {
            float x = rng.range(-kLimit, kLimit), z = rng.range(-kLimit, kLimit);
            float h = w.terrainHeight(x, z);
            if (h < 2.3f || h > 20.0f || w.slopeAt(x, z) > 0.5f) continue;
            float f = w.forestAmount(x, z);
            float prob = (f * 0.92f + 0.025f) * M(&VegetationConfig::trees, &DensityZone::trees, x, z);
            if (rng.uniform() > prob) continue;
            float u = rng.uniform(), acc = 0.0f;
            int var = 0;
            for (int k = 0; k < 4; ++k) { acc += wgt[k]; if (u <= acc) { var = k; break; } }
            float wdist = w.waterDistance(x, z, h);
            if (var == 3 && wdist > 40.0f) var = 0;
            else if (wdist > 3.0f && wdist < 18.0f && rng.uniform() < 0.35f) var = 3;
            if (h > 16.0f) var = 1;
            float sc = rng.range(smin[var], smax[var]);
            if (placeObject(w, rng, kTree, var, x, z, sc)) { trees.push_back({x, z}); ++placed; }
        }
    }
    // ---------------- palmeiras na praia ----------------
    {
        int placed = 0;
        for (int a = 0; a < 40000 && placed < 320; ++a) {
            float x = rng.range(-kLimit, kLimit), z = rng.range(-kLimit, kLimit);
            float h = w.terrainHeight(x, z);
            if (h < 0.7f || h > 2.0f || w.slopeAt(x, z) > 0.25f) continue;
            if (rng.uniform() > 0.25f * M(&VegetationConfig::trees, &DensityZone::trees, x, z)) continue;
            if (placeObject(w, rng, kPalm, rng.rangeInt(0, 1), x, z, rng.range(0.85f, 1.2f))) { trees.push_back({x, z}); ++placed; }
        }
    }
    // ---------------- pedras: encostas, margens, campo ----------------
    std::vector<Pt> rocks;
    {
        int placed = 0;
        for (int a = 0; a < 60000 && placed < 1000; ++a) {
            float x = rng.range(-kLimit, kLimit), z = rng.range(-kLimit, kLimit);
            float h = w.terrainHeight(x, z);
            float level = 0.0f;
            float wd = w.waterDistance(x, z, h, &level);
            if (h < level - 0.5f || h < -0.4f) continue;
            float sl = w.slopeAt(x, z);
            bool shore = wd < 5.0f;
            float chance = sl > 0.3f ? 0.7f : (shore ? 0.06f : (h > 22.0f ? 0.4f : 0.012f));
            chance *= M(&VegetationConfig::rocks, &DensityZone::rocks, x, z);
            if (rng.uniform() > chance) continue;
            int var;
            float sc;
            float r = rng.uniform();
            if (sl > 0.3f || h > 22.0f) { var = r < 0.45f ? 5 : (r < 0.7f ? 2 : 0); sc = var == 5 ? rng.range(0.8f, 1.6f) : rng.range(1.1f, 2.0f); }
            else if (shore) { var = r < 0.5f ? 7 : (r < 0.8f ? 6 : 4); sc = rng.range(0.8f, 1.5f); }
            else { static const int pick[5] = {0, 1, 3, 4, 6}; var = pick[rng.rangeInt(0, 4)]; sc = rng.range(0.8f, 1.5f); }
            if (!placeObject(w, rng, kRock, var, x, z, sc)) continue;
            rocks.push_back({x, z});
            ++placed;
            int extra = rng.rangeInt(0, 2);  // pedrinhas ao redor
            for (int k = 0; k < extra; ++k) {
                float ang = rng.range(0.0f, 6.28f), d = 1.6f * sc + rng.range(0.4f, 1.4f);
                float ex = x + std::cos(ang) * d, ez = z + std::sin(ang) * d;
                if (w.terrainHeight(ex, ez) < -0.1f) continue;
                placeObject(w, rng, kRock, 4, ex, ez, rng.range(0.5f, 1.0f));
            }
        }
    }
    // ---------------- toras caidas (so na floresta) ----------------
    std::vector<Pt> logs;
    {
        int placed = 0;
        for (int a = 0; a < 30000 && placed < 200; ++a) {
            float x = rng.range(-kLimit, kLimit), z = rng.range(-kLimit, kLimit);
            float h = w.terrainHeight(x, z);
            if (h < 2.5f || h > 18.0f || w.slopeAt(x, z) > 0.35f) continue;
            if (w.forestAmount(x, z) < 0.55f) continue;
            if (rng.uniform() > 0.06f * M(&VegetationConfig::logs, &DensityZone::logs, x, z)) continue;
            if (w.waterDistance(x, z, h) < 5.0f) continue;
            if (placeObject(w, rng, kLog, rng.rangeInt(0, 3), x, z, rng.range(0.9f, 1.3f))) { logs.push_back({x, z}); ++placed; }
        }
    }
    // ---------------- arbustos, samambaias, cogumelos, cobertura do chao ao redor das arvores ----------------
    for (const Pt& t : trees) {
        float h = w.terrainHeight(t.x, t.z);
        if (h < 1.6f) continue;
        float sh = M(&VegetationConfig::shrubs, &DensityZone::shrubs, t.x, t.z);
        float fe = M(&VegetationConfig::ferns, &DensityZone::ferns, t.x, t.z);
        if (rng.uniform() < 0.42f * sh) {
            float ang = rng.range(0, 6.28f), d = rng.range(2.6f, 4.6f);
            float r = rng.uniform();
            placeObject(w, rng, kBush, r < 0.6f ? 0 : (r < 0.8f ? 1 : 2), t.x + std::cos(ang) * d, t.z + std::sin(ang) * d, rng.range(0.8f, 1.3f));
        }
        int ferns = rng.rangeInt(0, 3);
        for (int k = 0; k < ferns; ++k)
            if (rng.uniform() < 0.8f * fe) {
                float ang = rng.range(0, 6.28f), d = rng.range(1.6f, 5.5f);
                placeObject(w, rng, kFern, rng.uniform() < 0.7f ? 0 : 1, t.x + std::cos(ang) * d, t.z + std::sin(ang) * d, rng.range(0.8f, 1.3f));
            }
        if (rng.uniform() < 0.12f) {
            float ang = rng.range(0, 6.28f), d = rng.range(1.5f, 3.5f);
            placeObject(w, rng, kMushroom, rng.rangeInt(0, 2), t.x + std::cos(ang) * d, t.z + std::sin(ang) * d, rng.range(0.8f, 1.4f));
        }
        if (rng.uniform() < 0.55f) {  // folhas caidas
            float ang = rng.range(0, 6.28f), d = rng.range(0.8f, 3.5f);
            placeObject(w, rng, kGroundCover, 0, t.x + std::cos(ang) * d, t.z + std::sin(ang) * d, rng.range(0.9f, 1.5f));
        }
        if (rng.uniform() < 0.15f) {
            float ang = rng.range(0, 6.28f), d = rng.range(1.0f, 3.5f);
            placeObject(w, rng, kGroundCover, 1, t.x + std::cos(ang) * d, t.z + std::sin(ang) * d, rng.range(0.9f, 1.3f));
        }
    }
    for (const Pt& l : logs) {  // cogumelos e samambaias junto das toras
        for (int k = 0; k < 2; ++k) {
            float ang = rng.range(0, 6.28f), d = rng.range(0.7f, 2.0f);
            if (rng.uniform() < 0.6f) placeObject(w, rng, kMushroom, rng.rangeInt(0, 2), l.x + std::cos(ang) * d, l.z + std::sin(ang) * d, rng.range(0.9f, 1.4f));
            else placeObject(w, rng, kFern, 0, l.x + std::cos(ang) * d, l.z + std::sin(ang) * d, rng.range(0.8f, 1.2f));
        }
    }
    for (const Pt& r : rocks) {  // plantinhas e pedrinhas junto das pedras
        if (rng.uniform() < 0.5f) {
            float ang = rng.range(0, 6.28f), d = rng.range(1.6f, 3.0f);
            placeObject(w, rng, kGroundCover, 3, r.x + std::cos(ang) * d, r.z + std::sin(ang) * d, rng.range(0.9f, 1.4f));
        }
        if (rng.uniform() < 0.25f) {
            float ang = rng.range(0, 6.28f), d = rng.range(1.8f, 3.2f);
            placeObject(w, rng, kBush, 0, r.x + std::cos(ang) * d, r.z + std::sin(ang) * d, rng.range(0.6f, 0.9f));
        }
    }
    // arbustos soltos nos campos e na orla
    {
        int placed = 0;
        for (int a = 0; a < 12000 && placed < 420; ++a) {
            float x = rng.range(-kLimit, kLimit), z = rng.range(-kLimit, kLimit);
            float h = w.terrainHeight(x, z);
            if (h < 1.6f || h > 18.0f || w.slopeAt(x, z) > 0.45f) continue;
            if (rng.uniform() > 0.5f * M(&VegetationConfig::shrubs, &DensityZone::shrubs, x, z)) continue;
            if (placeObject(w, rng, kBush, rng.uniform() < 0.3f ? 1 : 0, x, z, rng.range(0.8f, 1.4f))) ++placed;
        }
    }
    // plantas tropicais na orla da praia e borda da floresta
    {
        int placed = 0;
        for (int a = 0; a < 20000 && placed < 160; ++a) {
            float x = rng.range(-kLimit, kLimit), z = rng.range(-kLimit, kLimit);
            float h = w.terrainHeight(x, z);
            if (h < 1.7f || h > 3.8f || w.slopeAt(x, z) > 0.3f) continue;
            if (rng.uniform() > 0.2f) continue;
            if (placeObject(w, rng, kTropical, rng.rangeInt(0, 1), x, z, rng.range(0.9f, 1.4f))) ++placed;
        }
    }
    // ---------------- flores em manchas: campos, beira de trilhas e de agua ----------------
    {
        int made = 0;
        for (int patch = 0; patch < 4000 && made < 220; ++patch) {
            float cx = rng.range(-kLimit, kLimit), cz = rng.range(-kLimit, kLimit);
            float h = w.terrainHeight(cx, cz);
            if (h < 2.0f || h > 20.0f || w.slopeAt(cx, cz) > 0.3f) continue;
            if (w.forestAmount(cx, cz) > 0.6f) continue;
            if (rng.uniform() > 0.7f * M(&VegetationConfig::flowers, &DensityZone::flowers, cx, cz)) continue;
            int mainVar = rng.rangeInt(0, 2), count = rng.rangeInt(14, 34);
            for (int k = 0; k < count; ++k) {
                float ang = rng.range(0, 6.28f), d = 4.5f * std::sqrt(rng.uniform());
                int var = rng.uniform() < 0.2f ? rng.rangeInt(0, 2) : mainVar;
                placeObject(w, rng, kFlower, var, cx + std::cos(ang) * d, cz + std::sin(ang) * d, rng.range(0.9f, 1.4f));
            }
            ++made;
        }
    }
    // ---------------- plantas aquaticas: juncos nas margens, vitorias-regias na agua rasa ----------------
    {
        const WaterBodies& wb = WaterBodies::get();
        for (const LakeDef& l : wb.lakes()) {
            int tries = int(l.radius * 24.0f);
            for (int a = 0; a < tries; ++a) {
                float ang = rng.range(0, 6.28f), d = l.radius * rng.range(0.65f, 1.45f);
                float x = l.x + std::cos(ang) * d, z = l.z + std::sin(ang) * d;
                float lv = 0.0f;
                float fd = wb.freshDistance(x, z, &lv);
                float h = w.terrainHeight(x, z);
                if (fd > -0.9f && fd < 1.6f && h > lv - 0.55f && rng.uniform() < 0.5f) {
                    int n = rng.rangeInt(2, 4);
                    for (int k = 0; k < n; ++k)
                        placeObject(w, rng, kReed, 0, x + rng.range(-0.8f, 0.8f), z + rng.range(-0.8f, 0.8f), rng.range(0.8f, 1.3f), -1.0f, true);
                } else if (fd < -2.0f && fd > -11.0f && lv - h > 0.35f && lv - h < 1.4f && rng.uniform() < 0.06f) {
                    Placement p{};
                    p.category = kReed; p.variant = 1; p.yaw = rng.range(0, 6.28f); p.scale = rng.range(0.8f, 1.5f);
                    p.tint = Vec3(1, 1, 1); p.up = Vec3(0, 1, 0); p.pos = Vec3(x, lv + 0.02f, z);
                    w.addProp(p);
                }
            }
        }
        for (const RiverDef& r : wb.rivers()) {
            for (size_t i = 0; i < r.pts.size(); ++i) {
                const RiverPoint& pt = r.pts[i];
                if (pt.level < 0.4f) continue;
                for (int k = 0; k < 3; ++k) {
                    float ang = rng.range(0, 6.28f), d = pt.halfWidth + rng.range(-0.8f, 1.4f);
                    float x = pt.x + std::cos(ang) * d, z = pt.z + std::sin(ang) * d;
                    float lv = 0.0f;
                    float fd = wb.freshDistance(x, z, &lv);
                    if (fd > -0.6f && fd < 1.4f && w.terrainHeight(x, z) > lv - 0.5f && rng.uniform() < 0.45f)
                        placeObject(w, rng, kReed, 0, x, z, rng.range(0.8f, 1.2f), -1.0f, true);
                }
            }
        }
    }
    // ---------------- grama: baixa, alta, densa, com flores ----------------
    {
        int grass = 0;
        const float step = 2.0f;
        for (float gx = -kLimit; gx < kLimit && grass < 80000; gx += step) {
            for (float gz = -kLimit; gz < kLimit && grass < 80000; gz += step) {
                float x = gx + rng.range(-0.9f, 0.9f), z = gz + rng.range(-0.9f, 0.9f);
                float h = w.terrainHeight(x, z);
                if (h < 1.3f) continue;
                float sl = w.slopeAt(x, z);
                if (sl > 0.65f) continue;
                float dens = lerpf(0.14f, 0.68f, smoothstepf(0.3f, 0.7f, fbm(x * 0.03f + 5.0f, z * 0.03f - 8.0f, 2, 61)));
                dens *= smoothstepf(1.3f, 2.3f, h);
                float forest = w.forestAmount(x, z);
                dens *= 1.0f - 0.45f * forest;
                dens *= M(&VegetationConfig::grass, &DensityZone::grass, x, z);
                float pf = w.pathFactor(x, z);
                if (pf > 0.05f) continue;
                float fd = w.waterDistance(x, z, h);
                bool nearWater = fd > 1.5f && fd < 9.0f;
                float tallN = fbm(x * 0.05f - 20.0f, z * 0.05f + 12.0f, 2, 71);
                bool tall = (tallN > 0.58f && forest < 0.5f) || nearWater;
                if (nearWater) dens *= 1.3f;
                if (rng.uniform() > dens) continue;
                if (!w.isFree(x, z, 0.0f)) continue;
                int cat = kGrass, var = 0;
                float r = rng.uniform();
                if (tall) { cat = kTallGrass; var = r < 0.6f ? 0 : 1; }
                else if (r < 0.10f) var = 2;                               // com florzinhas
                else if (tallN < 0.35f && r < 0.5f) var = 1;               // tufos densos
                Vec3 tc = w.terrainColor(x, z, h, sl);
                Placement p{};
                p.category = cat; p.variant = var; p.yaw = rng.range(0, 6.28f);
                p.scale = rng.range(0.8f, 1.4f) * (tall ? 1.0f : 1.0f);
                p.tint = Vec3(clampf(tc.x * rng.range(1.0f, 1.15f), 0, 1.3f), clampf(tc.y * rng.range(1.05f, 1.22f), 0, 1.3f), clampf(tc.z * 0.92f, 0, 1.3f));
                p.up = Vec3(0, 1, 0);
                p.pos = Vec3(x, h - 0.02f, z);
                w.addProp(p);
                ++grass;
            }
        }
        // trevos no campo aberto
        int clover = 0;
        for (int a = 0; a < 8000 && clover < 360; ++a) {
            float x = rng.range(-kLimit, kLimit), z = rng.range(-kLimit, kLimit);
            float h = w.terrainHeight(x, z);
            if (h < 2.0f || h > 16.0f || w.forestAmount(x, z) > 0.5f) continue;
            if (placeObject(w, rng, kGroundCover, 2, x, z, rng.range(0.9f, 1.5f))) ++clover;
        }
    }
}

// ------------------------------------------------------------------ area de demonstracao
void placeDemoArea(World& w, const Vec3& c, float lakeX, float lakeZ, uint32_t seed) {
    Rng rng(seed ^ 0xD3D0u);
    (void)lakeX; (void)lakeZ;
    struct Item { int cat, var; float dx, dz, scale; };
    // dx: para leste (longe do lago), dz: norte/sul. Uma amostra de cada elemento, para avaliar o visual junto.
    const Item items[] = {
        // arvores: as sete variacoes
        {kTree, 0, 26, -20, 1.0f}, {kTree, 1, 34, -2, 1.0f}, {kTree, 2, 24, 14, 1.0f}, {kTree, 3, 14, -14, 1.0f},
        {kTree, 0, 20, 30, 0.9f}, {kTree, 1, 38, 20, 0.95f}, {kTree, 2, 12, 26, 0.9f}, {kTree, 3, 18, 2, 0.85f},
        {kTree, 0, 40, -22, 1.0f},
        // pedras e rochas com musgo
        {kRock, 0, 7, -16, 1.0f}, {kRock, 4, 10, -12, 0.9f}, {kRock, 3, 6, 18, 1.1f}, {kRock, 5, 3, 24, 1.1f},
        {kRock, 7, -4, -22, 1.0f}, {kRock, 6, -2, 20, 1.0f}, {kRock, 1, 16, 12, 1.0f}, {kRock, 2, 30, 8, 1.2f},
        // troncos caidos
        {kLog, 0, 12, -4, 1.0f}, {kLog, 1, 16, 6, 1.0f}, {kLog, 2, 9, 10, 1.0f}, {kLog, 3, 20, -8, 1.0f},
        // arbustos, samambaias, cogumelos, tropicais
        {kBush, 0, 12, -26, 1.1f}, {kBush, 1, 8, 28, 1.0f}, {kBush, 2, 22, -2, 1.1f}, {kBush, 0, 28, 24, 1.0f},
        {kFern, 0, 15, -10, 1.1f}, {kFern, 1, 19, -16, 1.1f}, {kFern, 0, 17, 10, 1.0f}, {kFern, 1, 25, 6, 1.0f},
        {kMushroom, 0, 13, -6, 1.2f}, {kMushroom, 1, 11, 12, 1.2f}, {kMushroom, 2, 21, -12, 1.3f},
        {kTropical, 0, 30, -12, 1.2f}, {kTropical, 1, 33, 12, 1.2f},
        // flores e grama
        {kFlower, 0, 4, 4, 1.2f}, {kFlower, 1, 5, -6, 1.2f}, {kFlower, 2, 8, 0, 1.2f},
        {kGrass, 1, 3, 0, 1.2f}, {kGrass, 2, 4, 8, 1.2f}, {kTallGrass, 0, 6, 14, 1.2f}, {kTallGrass, 1, 5, -16, 1.2f},
        {kGroundCover, 0, 18, -4, 1.4f}, {kGroundCover, 1, 14, 2, 1.2f}, {kGroundCover, 2, 7, -2, 1.4f}, {kGroundCover, 3, 8, -14, 1.4f},
    };
    for (const Item& it : items) {
        float x = c.x + it.dx, z = c.z + it.dz;
        if (it.cat == kFlower || it.cat == kGrass || it.cat == kTallGrass) {
            // manchas pequenas em vez de uma unica instancia
            int n = it.cat == kFlower ? 22 : 12;
            for (int k = 0; k < n; ++k) {
                float a = rng.range(0, 6.28f), d = 3.2f * std::sqrt(rng.uniform());
                placeObject(w, rng, it.cat, it.var, x + std::cos(a) * d, z + std::sin(a) * d, it.scale * rng.range(0.85f, 1.2f), -1.0f, true);
            }
        } else {
            placeObject(w, rng, it.cat, it.var, x, z, it.scale, -1.0f, true);
        }
    }
}

}  // namespace br
