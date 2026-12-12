#include "assets/ProceduralModels.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <vector>
#include "math/Noise.h"
#include "renderer/MeshBuilder.h"
#include "world/World.h"

namespace br {
namespace models {

namespace {

Vec3 C(float r, float g, float b) { return Vec3(r, g, b); }

// Icosfera (usada como nucleo solido das copas e nas pedras)
struct Ico {
    std::vector<Vec3> v;
    std::vector<std::array<int, 3>> f;
};

Ico makeIco() {
    const float t = (1.0f + std::sqrt(5.0f)) * 0.5f;
    Ico m;
    m.v = {normalize(Vec3(-1, t, 0)), normalize(Vec3(1, t, 0)), normalize(Vec3(-1, -t, 0)), normalize(Vec3(1, -t, 0)),
           normalize(Vec3(0, -1, t)), normalize(Vec3(0, 1, t)), normalize(Vec3(0, -1, -t)), normalize(Vec3(0, 1, -t)),
           normalize(Vec3(t, 0, -1)), normalize(Vec3(t, 0, 1)), normalize(Vec3(-t, 0, -1)), normalize(Vec3(-t, 0, 1))};
    m.f = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
           {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    // uma subdivisao: 42 vertices, 80 faces
    std::map<uint64_t, int> cache;
    auto midpoint = [&](int a, int bb) {
        uint64_t key = (uint64_t(std::min(a, bb)) << 32) | uint64_t(std::max(a, bb));
        auto it = cache.find(key);
        if (it != cache.end()) return it->second;
        m.v.push_back(normalize((m.v[a] + m.v[bb]) * 0.5f));
        int idx = int(m.v.size()) - 1;
        cache[key] = idx;
        return idx;
    };
    std::vector<std::array<int, 3>> nf;
    for (const auto& tri : m.f) {
        int ab = midpoint(tri[0], tri[1]), bc = midpoint(tri[1], tri[2]), ca = midpoint(tri[2], tri[0]);
        nf.push_back({tri[0], ab, ca});
        nf.push_back({tri[1], bc, ab});
        nf.push_back({tri[2], ca, bc});
        nf.push_back({ab, bc, ca});
    }
    m.f = nf;
    return m;
}

// Copa simplificada (LOD): so um icosaedro por nuvem, com cor por altura/sol (sem folhas individuais).
void addClumpLod(Builder& b, const Vec3& center, float radius, const Vec3& dark, const Vec3& mid, const Vec3& light,
                 const Vec3& canopyCenter, float aoLow, float aoHigh) {
    const Vec3 sunUp = normalize(Vec3(0.45f, 0.75f, 0.35f));
    const float t = (1.0f + std::sqrt(5.0f)) * 0.5f;
    const Vec3 dirs[12] = {normalize(Vec3(-1, t, 0)), normalize(Vec3(1, t, 0)), normalize(Vec3(-1, -t, 0)), normalize(Vec3(1, -t, 0)),
                           normalize(Vec3(0, -1, t)), normalize(Vec3(0, 1, t)), normalize(Vec3(0, -1, -t)), normalize(Vec3(0, 1, -t)),
                           normalize(Vec3(t, 0, -1)), normalize(Vec3(t, 0, 1)), normalize(Vec3(-t, 0, -1)), normalize(Vec3(-t, 0, 1))};
    static const int faces[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
                                     {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    uint32_t idx[12];
    for (int i = 0; i < 12; ++i) {
        Vec3 p = center + dirs[i] * (radius * 0.98f);
        Vec3 n = normalize(dirs[i] * 0.6f + normalize(p - canopyCenter) * 0.4f + Vec3(0, 0.15f, 0));
        float ao = smoothstepf(aoLow, aoHigh, p.y), sunT = clampf(dot(n, sunUp) * 0.5f + 0.5f, 0, 1);
        float k = clampf(0.55f * sunT + 0.45f * ao, 0, 1);
        Vec3 col = k < 0.5f ? lerp(dark, mid, k * 2.0f) : lerp(mid, light, (k - 0.5f) * 2.0f * 0.6f);
        idx[i] = b.vertex(p, n, col, 0.0f);
    }
    for (const auto& f : faces) b.tri(idx[f[0]], idx[f[1]], idx[f[2]]);
}

// Nuvem de folhas "estilo anime pintado":
//  - NUCLEO SOLIDO (icosfera suave) por baixo: nenhuma folhagem fica "vazada" (nao se ve o ceu atraves da copa);
//  - folhas em formato de pipa por cima, cada uma com UM tom chapado (sombra / meio / luz), escolhido pela
//    direcao em relacao ao sol e pela altura. Isso forma manchas de luz amarelo-esverdeadas no topo, como no anime.
void addLeafClump(Builder& b, Rng& rng, const Vec3& center, float radius, int count, float leafLen,
                  const Vec3& dark, const Vec3& mid, const Vec3& light, const Vec3& canopyCenter,
                  float aoLow, float aoHigh, float swayScale) {
    const Vec3 sunUp = normalize(Vec3(0.45f, 0.75f, 0.35f));  // direcao para o sol (mesma luz do renderizador)

    // ---- nucleo solido ----
    {
        Ico ico = makeIco();
        const float coreR = radius * 0.80f;
        std::vector<uint32_t> idx(ico.v.size());
        for (size_t i = 0; i < ico.v.size(); ++i) {
            Vec3 p = center + ico.v[i] * coreR;
            Vec3 n = normalize(ico.v[i] * 0.6f + normalize(p - canopyCenter) * 0.4f + Vec3(0, 0.15f, 0));
            float ao = smoothstepf(aoLow, aoHigh, p.y);
            float sunT = clampf(dot(n, sunUp) * 0.5f + 0.5f, 0, 1);
            float t = clampf(0.55f * sunT + 0.45f * ao, 0, 1);
            Vec3 col = t < 0.5f ? lerp(dark, mid, t * 2.0f) : lerp(mid, light, (t - 0.5f) * 2.0f * 0.35f);
            float h01 = clampf(p.y / (aoHigh + 1.0f), 0.2f, 1.0f);
            idx[i] = b.vertex(p, n, col * 0.92f, 0.25f * swayScale * h01);
        }
        for (const auto& f : ico.f) b.tri(idx[f[0]], idx[f[1]], idx[f[2]]);
    }

    // ---- folhas pintadas ----
    const float hueShift = rng.range(0.0f, 0.3f);
    for (int i = 0; i < count; ++i) {
        Vec3 d = rng.unitSphere();
        if (d.y < -0.2f) d.y = -d.y * 0.5f;  // menos folhas viradas para baixo
        d = normalize(d);
        float rr = radius * rng.range(0.72f, 1.0f);
        Vec3 pos = center + d * rr;
        Vec3 dir = normalize(d + Vec3(0, -0.2f, 0) + rng.unitSphere() * 0.35f);
        Vec3 side = cross(dir, rng.unitSphere());
        if (length(side) < 1e-3f) side = Vec3(1, 0, 0);
        side = normalize(side);
        float len = leafLen * rng.range(0.9f, 1.35f);
        float width = len * 0.62f;

        Vec3 n1 = normalize(pos - center), n2 = normalize(pos - canopyCenter);
        Vec3 n = normalize(n1 * 0.5f + n2 * 0.5f + Vec3(0, 0.2f, 0));

        float ao = smoothstepf(aoLow, aoHigh, pos.y);
        float sunT = clampf(dot(n, sunUp) * 0.5f + 0.5f, 0, 1);
        float t = 0.50f * sunT + 0.40f * ao + (rng.uniform() - 0.5f) * 0.36f + hueShift * 0.1f;
        Vec3 tone = t < 0.40f ? dark : (t < 0.70f ? mid : light);
        float jitter = rng.range(0.95f, 1.05f);
        Vec3 cb = tone * (0.90f * jitter), ct = tone * jitter;
        float h01 = clampf(pos.y / (aoHigh + 1.0f), 0.2f, 1.0f);
        b.leaf(pos, dir, side, len, width, n, cb, ct, 0.25f * swayScale * h01, 0.85f * swayScale * h01);
    }
}

}  // namespace

// ------------------------------------------------------------------ ARVORE
MeshData broadleafTree(int variant, bool lod) {
    Builder b;
    Rng rng(1234u + uint32_t(variant) * 911u);
    // paleta anime: sombras verde-azuladas, tom base saturado, luz amarelo-limao (variante 3 = cerejeira)
    static const Vec3 dark[4] = {C(0.09f, 0.34f, 0.30f), C(0.16f, 0.38f, 0.22f), C(0.05f, 0.30f, 0.34f), C(0.62f, 0.28f, 0.46f)};
    static const Vec3 mid[4] = {C(0.20f, 0.58f, 0.22f), C(0.38f, 0.68f, 0.20f), C(0.14f, 0.56f, 0.40f), C(0.95f, 0.55f, 0.72f)};
    static const Vec3 light[4] = {C(0.66f, 0.88f, 0.24f), C(0.88f, 0.94f, 0.30f), C(0.52f, 0.88f, 0.48f), C(1.00f, 0.88f, 0.93f)};

    const float trunkH = 3.4f + rng.range(0.0f, 1.2f);
    const float bendA = rng.range(0.0f, 2.0f * kPi), bend = rng.range(0.2f, 0.55f);
    std::vector<Vec3> pts;
    const std::vector<float> radii = {0.60f, 0.40f, 0.33f, 0.28f, 0.23f, 0.19f, 0.15f};
    for (int i = 0; i < 7; ++i) {
        float t = float(i) / 6.0f;
        pts.push_back(Vec3(std::cos(bendA) * bend * t * t * 2.0f, trunkH * t, std::sin(bendA) * bend * t * t * 2.0f));
    }
    b.tube(pts, radii, lod ? 5 : 8, C(0.38f, 0.27f, 0.20f), C(0.56f, 0.41f, 0.29f), false);

    const Vec3 top = pts.back();
    struct Clump { Vec3 c; float r; };
    std::vector<Clump> clumps;
    clumps.push_back({top + Vec3(0, 1.5f, 0), 2.7f});
    for (int k = 0; k < 5; ++k) {
        float a = float(k) * 2.0f * kPi / 5.0f + rng.range(-0.4f, 0.4f), rad = rng.range(1.7f, 2.4f);
        clumps.push_back({top + Vec3(std::cos(a) * rad, rng.range(0.1f, 1.0f), std::sin(a) * rad), rng.range(1.7f, 2.1f)});
    }
    // galhos ate as nuvens laterais
    for (size_t k = 1; k < clumps.size() && !lod; ++k) {
        Vec3 from = pts[3];
        Vec3 to = lerp(top, clumps[k].c, 0.85f);
        std::vector<Vec3> bp = {from, lerp(from, to, 0.5f) + Vec3(0, 0.35f, 0), to};
        b.tube(bp, {0.16f, 0.11f, 0.07f}, 6, C(0.40f, 0.29f, 0.21f), C(0.50f, 0.37f, 0.27f), false);
    }
    const Vec3 canopyCenter = top + Vec3(0, 1.6f, 0);
    for (const Clump& cl : clumps) {
        if (lod) { addClumpLod(b, cl.c, cl.r, dark[variant], mid[variant], light[variant], canopyCenter, trunkH - 0.5f, trunkH + 3.8f); continue; }
        addLeafClump(b, rng, cl.c, cl.r, 58, 1.05f * (cl.r / 2.2f), dark[variant], mid[variant], light[variant],
                     canopyCenter, trunkH - 0.5f, trunkH + 3.8f, 1.0f);
    }
    return b.data;
}

// ------------------------------------------------------------------ PALMEIRA
MeshData palmTree(int variant) {
    Builder b;
    Rng rng(777u + uint32_t(variant) * 313u);
    const float H = 6.0f + rng.range(0.0f, 2.0f);
    const float leanA = rng.range(0.0f, 2.0f * kPi), lean = rng.range(1.2f, 2.2f);
    std::vector<Vec3> pts;
    std::vector<float> radii;
    const int rings = 9;
    for (int i = 0; i < rings; ++i) {
        float t = float(i) / float(rings - 1);
        pts.push_back(Vec3(std::cos(leanA) * lean * t * t, H * t, std::sin(leanA) * lean * t * t));
        radii.push_back(0.30f - 0.12f * t + (i == 0 ? 0.12f : 0.0f));
    }
    b.tube(pts, radii, 8, C(0.55f, 0.42f, 0.30f), C(0.44f, 0.33f, 0.24f), true);

    const Vec3 crown = pts.back();
    const int fronds = 10;
    for (int f = 0; f < fronds; ++f) {
        float a = float(f) * 2.0f * kPi / float(fronds) + rng.range(-0.15f, 0.15f);
        Vec3 hdir(std::cos(a), 0, std::sin(a));
        float L = rng.range(3.0f, 3.8f);
        const int pn = 7;
        std::vector<Vec3> fp;
        for (int j = 0; j < pn; ++j) {
            float s = float(j) / float(pn - 1);
            float lift = std::sin(s * kPi * 0.55f) * L * 0.42f - s * s * L * 0.40f;
            fp.push_back(crown + hdir * (L * s) + Vec3(0, lift + 0.2f, 0));
        }
        for (int j = 1; j < pn; ++j) {
            Vec3 tangent = normalize(fp[j] - fp[j - 1]);
            float s = float(j) / float(pn - 1);
            for (int sd = -1; sd <= 1; sd += 2) {
                Vec3 sideDir = cross(tangent, Vec3(0, 1, 0));
                sideDir = normalize(sideDir) * float(sd);
                Vec3 dir = normalize(tangent * 0.45f + sideDir + Vec3(0, -0.55f, 0));
                Vec3 leafSide = normalize(cross(dir, tangent));
                float len = 1.45f * (1.0f - 0.45f * s);
                Vec3 n = normalize(Vec3(0, 0.7f, 0) + hdir * 0.4f + sideDir * 0.2f);
                Vec3 cb = C(0.08f, 0.40f, 0.28f) * (0.8f + 0.2f * s), ct = C(0.62f, 0.90f, 0.28f);
                b.leaf(fp[j], dir, leafSide, len, 0.34f, n, cb, ct, 0.3f * s, 0.9f);
            }
        }
    }
    return b.data;
}

// ------------------------------------------------------------------ PEDRAS
namespace {

void addRockBlob(Builder& b, Rng& rng, const Vec3& center, float radius, const Vec3& scale, bool mossy) {
    Ico ico = makeIco();
    std::vector<Vec3> pos(ico.v.size());
    for (size_t i = 0; i < ico.v.size(); ++i) {
        float r = 1.0f + (rng.uniform() - 0.5f) * 0.5f;
        pos[i] = center + Vec3(ico.v[i].x * scale.x, ico.v[i].y * scale.y, ico.v[i].z * scale.z) * (radius * r);
    }
    for (const auto& f : ico.f) {
        Vec3 a = pos[f[0]], bb = pos[f[1]], c = pos[f[2]];
        Vec3 cen = (a + bb + c) * (1.0f / 3.0f);
        Vec3 n = normalize(cross(bb - a, c - a));
        if (dot(n, cen - center) < 0) { std::swap(bb, c); n = n * -1.0f; }
        float tone = 0.82f + 0.30f * rng.uniform();
        Vec3 col = mul(C(0.60f, 0.59f, 0.61f), Vec3(tone, tone, tone * 1.03f));
        col = col * (0.74f + 0.26f * clampf(n.y * 0.5f + 0.5f, 0, 1) * 1.3f);
        if (mossy) col = lerp(col, C(0.38f, 0.62f, 0.24f), smoothstepf(0.42f, 0.72f, n.y) * 0.9f);
        float low = (cen.y - center.y) / (radius * scale.y);
        col = col * (0.76f + 0.24f * smoothstepf(-0.9f, 0.2f, low));
        b.flatTri(a, bb, c, col);
    }
}

}  // namespace

namespace {
struct RockBlob { float ox, oy, oz, radius, sx, sy, sz; bool mossy; };
const std::vector<RockBlob>& rockBlobs(int variant) {
    static const std::vector<RockBlob> table[4] = {
        {{0.0f, 0.25f, 0.0f, 1.0f, 1.0f, 0.8f, 0.95f, true}},
        {{0.0f, 0.2f, 0.0f, 1.0f, 1.45f, 0.5f, 1.0f, true}},
        {{0.0f, 0.45f, 0.0f, 0.9f, 0.75f, 1.2f, 0.8f, false}},
        {{0.0f, 0.25f, 0.0f, 0.9f, 1.0f, 0.8f, 1.0f, true},
         {1.0f, 0.12f, 0.4f, 0.55f, 1.0f, 0.8f, 0.9f, false},
         {-0.8f, 0.1f, 0.7f, 0.42f, 1.0f, 0.7f, 1.0f, true}}};
    return table[variant < 0 ? 0 : (variant > 3 ? 3 : variant)];
}
}  // namespace

MeshData rock(int variant) {
    Builder b;
    Rng rng(4242u + uint32_t(variant) * 57u);
    for (const RockBlob& rb : rockBlobs(variant))
        addRockBlob(b, rng, Vec3(rb.ox, rb.oy, rb.oz), rb.radius, Vec3(rb.sx, rb.sy, rb.sz), rb.mossy);
    return b.data;
}

// Circulos de colisao cobrindo cada pedaco da pedra (o contorno real tem ruido de ate +-25% no raio).
std::vector<LocalCircle> rockColliders(int variant) {
    std::vector<LocalCircle> out;
    for (const RockBlob& rb : rockBlobs(variant)) {
        const float ex = rb.radius * rb.sx * 1.10f, ez = rb.radius * rb.sz * 1.10f;
        const float top = rb.oy + rb.radius * rb.sy * 1.15f;
        if (ex > ez * 1.25f) {  // pedra alongada em x: varios circulos ao longo do eixo
            int n = int(std::ceil(ex / ez));
            for (int i = 0; i < n; ++i) {
                float t = n == 1 ? 0.0f : (float(i) / float(n - 1)) * 2.0f - 1.0f;
                out.push_back({rb.ox + t * (ex - ez), rb.oz, ez, top});
            }
        } else if (ez > ex * 1.25f) {
            int n = int(std::ceil(ez / ex));
            for (int i = 0; i < n; ++i) {
                float t = n == 1 ? 0.0f : (float(i) / float(n - 1)) * 2.0f - 1.0f;
                out.push_back({rb.ox, rb.oz + t * (ez - ex), ex, top});
            }
        } else {
            out.push_back({rb.ox, rb.oz, std::max(ex, ez), top});
        }
    }
    return out;
}

// ------------------------------------------------------------------ ARBUSTO
MeshData bush(int variant) {
    Builder b;
    Rng rng(999u + uint32_t(variant) * 17u);
    const Vec3 dark = variant == 1 ? C(0.10f, 0.36f, 0.26f) : C(0.09f, 0.34f, 0.30f);
    const Vec3 mid = variant == 1 ? C(0.22f, 0.60f, 0.26f) : C(0.20f, 0.60f, 0.24f);
    const Vec3 light = variant == 1 ? C(1.0f, 0.62f, 0.76f) : C(0.68f, 0.90f, 0.28f);
    const Vec3 cc(0, 0.55f, 0);
    const Vec3 centers[3] = {Vec3(0, 0.55f, 0), Vec3(0.6f, 0.4f, 0.3f), Vec3(-0.55f, 0.42f, -0.2f)};
    for (const Vec3& c : centers) addLeafClump(b, rng, c, 0.75f, 34, 0.55f, dark, mid, light, cc, 0.0f, 1.4f, 0.8f);
    return b.data;
}

// ------------------------------------------------------------------ CASAS
// Pontos de loot (coordenadas locais): um perto das caixas, outro perto do suporte de armas.
std::vector<LocalPoint> houseLootSpots(int v) {
    const float hw = kHouseHalfW[v], hd = kHouseHalfD[v], t = kHouseWallT;
    return {{hw - t - 0.9f, -hd + t + 1.9f}, {-hw + t + 0.9f, 0.0f}};
}

// Casa OCA e SEM PORTA: paredes com espessura, vao livre na frente (+z), piso de madeira, telhado de duas aguas
// com empenas fechadas, caixas de suprimento e suporte de armas por dentro (o jogador entra para coletar).
MeshData house(int v) {
    Builder b;
    const float hw = kHouseHalfW[v], hd = kHouseHalfD[v], wallH = kHouseWall[v];
    const float t = kHouseWallT, dw = kHouseDoorHalfW, fy = kHouseFloorY;
    const Vec3 plaster[3] = {C(0.99f, 0.93f, 0.80f), C(0.84f, 0.94f, 0.98f), C(0.82f, 0.60f, 0.38f)};
    const Vec3 roofC[3] = {C(0.90f, 0.30f, 0.22f), C(0.22f, 0.56f, 0.74f), C(0.88f, 0.52f, 0.20f)};
    const Vec3 wood = C(0.42f, 0.27f, 0.18f), stone = C(0.58f, 0.57f, 0.55f), white = C(0.97f, 0.96f, 0.92f);
    const Vec3 glass = C(0.35f, 0.62f, 0.85f), floorCol = C(0.66f, 0.47f, 0.30f);

    // fundacao de pedra (desce para esconder o desnivel) e piso de madeira interno
    b.box(Vec3(-hw - 0.15f, -1.8f, -hd - 0.15f), Vec3(hw + 0.15f, fy - 0.02f, hd + 0.15f), stone, stone * 1.05f);
    b.box(Vec3(-hw, fy - 0.2f, -hd), Vec3(hw, fy, hd), floorCol * 0.9f, floorCol);

    // paredes (a frente e dividida em duas partes + verga: o vao de entrada fica livre, sem porta)
    auto wall = [&](float x0, float z0, float x1, float z1, float y0, float y1) {
        b.box(Vec3(x0, y0, z0), Vec3(x1, y1, z1), plaster[v], plaster[v] * 1.03f);
    };
    wall(-hw, -hd, hw, -hd + t, fy, wallH);          // fundo
    wall(-hw, -hd, -hw + t, hd, fy, wallH);          // esquerda
    wall(hw - t, -hd, hw, hd, fy, wallH);            // direita
    wall(-hw, hd - t, -dw, hd, fy, wallH);           // frente (esquerda do vao)
    wall(dw, hd - t, hw, hd, fy, wallH);             // frente (direita do vao)
    const float doorTop = fy + 1.95f;
    wall(-dw, hd - t, dw, hd, doorTop, wallH);       // verga acima do vao
    // moldura de madeira do vao (so moldura, nao ha folha de porta)
    b.box(Vec3(-dw - 0.10f, fy, hd - t - 0.03f), Vec3(-dw, doorTop, hd + 0.06f), wood, wood);
    b.box(Vec3(dw, fy, hd - t - 0.03f), Vec3(dw + 0.10f, doorTop, hd + 0.06f), wood, wood);
    b.box(Vec3(-dw - 0.10f, doorTop - 0.12f, hd - t - 0.03f), Vec3(dw + 0.10f, doorTop + 0.06f, hd + 0.06f), wood, wood);

    // estrutura de madeira: quatro pilares e vigas superiores
    const float p = 0.12f;
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            b.box(Vec3(sx * hw - p * 1.4f, fy, sz * hd - p * 1.4f), Vec3(sx * hw + p * 1.4f, wallH, sz * hd + p * 1.4f), wood, wood);
    b.box(Vec3(-hw - 0.05f, wallH - 0.22f, hd - 0.04f), Vec3(hw + 0.05f, wallH - 0.05f, hd + 0.06f), wood, wood);
    b.box(Vec3(-hw - 0.05f, wallH - 0.22f, -hd - 0.06f), Vec3(hw + 0.05f, wallH - 0.05f, -hd + 0.04f), wood, wood);
    b.box(Vec3(hw - 0.04f, wallH - 0.22f, -hd), Vec3(hw + 0.06f, wallH - 0.05f, hd), wood, wood);
    b.box(Vec3(-hw - 0.06f, wallH - 0.22f, -hd), Vec3(-hw + 0.04f, wallH - 0.05f, hd), wood, wood);
    // vigas atravessando o teto por dentro
    for (int sx = -1; sx <= 1; sx += 2)
        b.box(Vec3(sx * hw * 0.5f - 0.09f, wallH - 0.22f, -hd + t), Vec3(sx * hw * 0.5f + 0.09f, wallH - 0.05f, hd - t), wood * 0.9f, wood);
    if (v == 2)  // cabana de tabuas: vigas horizontais por fora
        for (int k = 0; k < 4; ++k) {
            float y = 0.9f + float(k) * 0.4f;
            b.box(Vec3(-hw - 0.03f, y, hd - 0.02f), Vec3(hw + 0.03f, y + 0.07f, hd + 0.05f), wood * 0.85f, wood);
            b.box(Vec3(-hw - 0.03f, y, -hd - 0.05f), Vec3(hw + 0.03f, y + 0.07f, -hd + 0.02f), wood * 0.85f, wood);
        }

    // telhado de duas aguas em fileiras (telhas alternando tom)
    const float ov = 0.55f, eaveY = wallH - 0.15f, ridgeH = wallH + hd * 0.85f;
    const float xl = -hw - ov, xr = hw + ov, zf = hd + ov;
    const int rows = 4;
    for (int r = 0; r < rows; ++r) {
        float t0 = float(r) / float(rows), t1 = float(r + 1) / float(rows);
        Vec3 col = roofC[v] * ((r % 2 == 0) ? 1.0f : 0.88f);
        auto pf = [&](float x, float t) { return Vec3(x, lerpf(eaveY, ridgeH, t), lerpf(zf, 0.0f, t)); };
        auto pb = [&](float x, float t) { return Vec3(x, lerpf(eaveY, ridgeH, t), lerpf(-zf, 0.0f, t)); };
        b.flatQuad(pf(xl, t0), pf(xr, t0), pf(xr, t1), pf(xl, t1), col);
        b.flatQuad(pb(xr, t0), pb(xl, t0), pb(xl, t1), pb(xr, t1), col * 0.97f);
    }
    // parte de baixo do telhado (visivel olhando de baixo)
    b.flatQuad(Vec3(xl, eaveY - 0.08f, zf), Vec3(xl, ridgeH - 0.08f, 0), Vec3(xr, ridgeH - 0.08f, 0), Vec3(xr, eaveY - 0.08f, zf), C(0.62f, 0.44f, 0.30f));
    b.flatQuad(Vec3(xr, eaveY - 0.08f, -zf), Vec3(xr, ridgeH - 0.08f, 0), Vec3(xl, ridgeH - 0.08f, 0), Vec3(xl, eaveY - 0.08f, -zf), C(0.62f, 0.44f, 0.30f));
    // empenas FECHADAS nas pontas do telhado (x = +-hw), preenchendo do topo da parede ate a parte de baixo do telhado
    auto roofUnder = [&](float z) {
        float tt = 1.0f - std::fabs(z) / zf;
        return lerpf(eaveY, ridgeH, tt) - 0.06f;
    };
    auto faceOut = [&](Vec3 a, Vec3 c, Vec3 d, const Vec3& out, const Vec3& col) {  // triangulo virado para 'out'
        if (dot(cross(c - a, d - a), out) < 0) std::swap(c, d);
        b.flatTri(a, c, d, col);
    };
    const float yuh = roofUnder(hd), yu0 = roofUnder(0.0f);
    for (int sx = -1; sx <= 1; sx += 2) {
        const float x = float(sx) * hw;
        const Vec3 out(float(sx), 0, 0);
        const Vec3 col = plaster[v] * (sx > 0 ? 0.98f : 0.90f);
        Vec3 A(x, wallH, -hd), B(x, wallH, hd), Cc(x, yuh, hd), D(x, yu0, 0.0f), E(x, yuh, -hd);
        faceOut(A, B, Cc, out, col);
        faceOut(A, Cc, E, out, col);
        faceOut(E, Cc, D, out, col);
    }
    // frestas entre o topo da parede e o telhado, na frente e no fundo
    for (int sz = -1; sz <= 1; sz += 2) {
        const float z = float(sz) * hd;
        const Vec3 out(0, 0, float(sz));
        const Vec3 col = plaster[v] * (sz > 0 ? 0.98f : 0.90f);
        Vec3 A(-hw, wallH, z), B(hw, wallH, z), Cc(hw, yuh, z), D(-hw, yuh, z);
        faceOut(A, B, Cc, out, col);
        faceOut(A, Cc, D, out, col);
    }
    // cumeeira e chamine (por fora, encostada na parede dos fundos)
    b.box(Vec3(xl, ridgeH - 0.06f, -0.14f), Vec3(xr, ridgeH + 0.12f, 0.14f), roofC[v] * 0.8f, roofC[v] * 0.9f);
    {
        const float cx = hw * 0.45f;
        b.box(Vec3(cx, -0.4f, -hd - 0.75f), Vec3(cx + 0.75f, wallH + 1.2f, -hd + 0.02f), C(0.66f, 0.38f, 0.30f), C(0.42f, 0.25f, 0.21f));
        b.box(Vec3(cx - 0.08f, wallH + 1.2f, -hd - 0.83f), Vec3(cx + 0.83f, wallH + 1.36f, -hd + 0.10f), stone * 0.85f, stone * 0.9f);
    }

    // por dentro: caixas de suprimentos e suporte com armas (os pontos de loot ficam aqui)
    {
        const Vec3 crateS = C(0.62f, 0.44f, 0.26f), crateT = C(0.74f, 0.55f, 0.33f), band = C(0.30f, 0.22f, 0.16f);
        const float c1x = hw - t - 0.9f, c1z = -hd + t + 0.8f;
        b.box(Vec3(c1x - 0.33f, fy, c1z - 0.33f), Vec3(c1x + 0.33f, fy + 0.66f, c1z + 0.33f), crateS, crateT);
        b.box(Vec3(c1x - 0.345f, fy + 0.26f, c1z - 0.345f), Vec3(c1x + 0.345f, fy + 0.34f, c1z + 0.345f), band, band);
        const float c2x = hw - t - 0.5f, c2z = -hd + t + 1.65f;
        b.box(Vec3(c2x - 0.24f, fy, c2z - 0.24f), Vec3(c2x + 0.24f, fy + 0.46f, c2z + 0.24f), C(0.34f, 0.42f, 0.28f), C(0.42f, 0.50f, 0.34f));
        const float rx = -hw + t;  // suporte de armas na parede da esquerda
        b.box(Vec3(rx, fy + 0.95f, -1.3f), Vec3(rx + 0.20f, fy + 1.02f, 1.3f), wood, wood * 1.1f);
        b.box(Vec3(rx, fy + 1.45f, -1.3f), Vec3(rx + 0.20f, fy + 1.52f, 1.3f), wood, wood * 1.1f);
        for (int k = 0; k < 2; ++k) {  // dois fuzis apoiados nos suportes
            const float yy = fy + 1.02f + float(k) * 0.5f, zz0 = -0.95f + float(k) * 0.25f;
            b.box(Vec3(rx + 0.03f, yy, zz0), Vec3(rx + 0.10f, yy + 0.06f, zz0 + 1.0f), C(0.20f, 0.21f, 0.24f), C(0.30f, 0.31f, 0.35f));
            b.box(Vec3(rx + 0.03f, yy - 0.02f, zz0 + 1.0f), Vec3(rx + 0.12f, yy + 0.10f, zz0 + 1.42f), C(0.46f, 0.30f, 0.18f), C(0.56f, 0.38f, 0.24f));
        }
    }

    // janelas (frente e lados) com cruz, persianas e jardineira de flores
    auto window = [&](float cx, float cy, float cz, bool alongX, int dirSign) {
        float hxz = 0.45f, hy = 0.45f, d = 0.08f;
        auto ext = [&](float ax, float ay, float depth0, float depth1) {
            // devolve caixa (min,max) para a orientacao pedida
            Vec3 mn, mx;
            if (alongX) {  // janela numa parede voltada para +z/-z
                mn = Vec3(cx - ax, cy - ay, cz + depth0 * dirSign < cz + depth1 * dirSign ? cz + depth0 * dirSign : cz + depth1 * dirSign);
                mx = Vec3(cx + ax, cy + ay, cz + depth0 * dirSign > cz + depth1 * dirSign ? cz + depth0 * dirSign : cz + depth1 * dirSign);
            } else {       // parede voltada para +x/-x
                mn = Vec3(cx + depth0 * dirSign < cx + depth1 * dirSign ? cx + depth0 * dirSign : cx + depth1 * dirSign, cy - ay, cz - ax);
                mx = Vec3(cx + depth0 * dirSign > cx + depth1 * dirSign ? cx + depth0 * dirSign : cx + depth1 * dirSign, cy + ay, cz + ax);
            }
            return std::make_pair(mn, mx);
        };
        auto fr = ext(hxz + 0.07f, hy + 0.07f, -0.02f, d);
        b.box(fr.first, fr.second, white, white);
        auto gl = ext(hxz, hy, 0.0f, d + 0.04f);
        b.box(gl.first, gl.second, glass, glass * 1.2f);
        auto c1 = ext(0.025f, hy, 0.0f, d + 0.07f);
        b.box(c1.first, c1.second, white, white);
        auto c2 = ext(hxz, 0.025f, 0.0f, d + 0.07f);
        b.box(c2.first, c2.second, white, white);
        for (int s = -1; s <= 1; s += 2) {  // persianas
            float off = float(s) * (hxz + 0.28f);
            Vec3 mn, mx;
            if (alongX) {
                float zA = cz, zB = cz + (d + 0.03f) * float(dirSign);
                mn = Vec3(cx + off - 0.2f, cy - hy, std::min(zA, zB)); mx = Vec3(cx + off + 0.2f, cy + hy, std::max(zA, zB));
            } else {
                float xA = cx, xB = cx + (d + 0.03f) * float(dirSign);
                mn = Vec3(std::min(xA, xB), cy - hy, cz + off - 0.2f); mx = Vec3(std::max(xA, xB), cy + hy, cz + off + 0.2f);
            }
            b.box(mn, mx, roofC[v] * 0.95f, roofC[v]);
        }
        // jardineira
        Vec3 mn, mx;
        if (alongX) {
            float zA = cz, zB = cz + 0.3f * float(dirSign);
            mn = Vec3(cx - hxz - 0.05f, cy - hy - 0.28f, std::min(zA, zB)); mx = Vec3(cx + hxz + 0.05f, cy - hy - 0.08f, std::max(zA, zB));
        } else {
            float xA = cx, xB = cx + 0.3f * float(dirSign);
            mn = Vec3(std::min(xA, xB), cy - hy - 0.28f, cz - hxz - 0.05f); mx = Vec3(std::max(xA, xB), cy - hy - 0.08f, cz + hxz + 0.05f);
        }
        b.box(mn, mx, wood, wood);
        const Vec3 petal[3] = {C(1.0f, 0.55f, 0.70f), C(1.0f, 0.85f, 0.30f), C(0.98f, 0.98f, 0.95f)};
        for (int k = 0; k < 5; ++k) {
            float t = (float(k) / 4.0f - 0.5f) * 2.0f * (hxz - 0.05f);
            Vec3 cpos = alongX ? Vec3(cx + t, cy - hy - 0.05f, cz + 0.15f * float(dirSign)) : Vec3(cx + 0.15f * float(dirSign), cy - hy - 0.05f, cz + t);
            b.box(cpos - Vec3(0.07f, 0.0f, 0.07f), cpos + Vec3(0.07f, 0.2f, 0.07f), petal[k % 3], petal[k % 3]);
        }
    };
    window(-hw * 0.58f, 1.55f, hd, true, +1);
    window(hw * 0.58f, 1.55f, hd, true, +1);
    window(hw, 1.55f, 0.0f, false, +1);
    window(-hw, 1.55f, 0.0f, false, -1);
    return b.data;
}

// ------------------------------------------------------------------ GRAMA
MeshData grassTuft(int variant) {
    Builder b;
    Rng rng(500u + uint32_t(variant) * 29u);
    const int blades = variant == 0 ? 8 : 6;
    const float baseH = variant == 0 ? 0.55f : 0.95f;
    for (int i = 0; i < blades; ++i) {
        float a = rng.range(0.0f, 2.0f * kPi), r = rng.range(0.0f, 0.16f);
        Vec3 base(std::cos(a) * r, 0, std::sin(a) * r);
        float h = baseH * rng.range(0.7f, 1.2f), w = (variant == 0 ? 0.07f : 0.055f) * rng.range(0.85f, 1.2f);
        float lean = rng.range(0.0f, 2.0f * kPi), f = rng.range(0.0f, kPi);
        Vec3 leanDir(std::cos(lean), 0, std::sin(lean));
        Vec3 side(std::cos(f), 0, std::sin(f));
        Vec3 mid = base + Vec3(0, h * 0.55f, 0) + leanDir * (h * 0.10f);
        Vec3 tip = base + Vec3(0, h, 0) + leanDir * (h * 0.32f);
        Vec3 n(0, 1, 0);
        float sw = h / 0.6f;
        uint32_t bl = b.vertex(base - side * w, n, C(0.55f, 0.55f, 0.55f), 0.0f);
        uint32_t br_ = b.vertex(base + side * w, n, C(0.55f, 0.55f, 0.55f), 0.0f);
        uint32_t ml = b.vertex(mid - side * (w * 0.7f), n, C(0.85f, 0.85f, 0.85f), 0.55f * sw);
        uint32_t mr = b.vertex(mid + side * (w * 0.7f), n, C(0.85f, 0.85f, 0.85f), 0.55f * sw);
        uint32_t tp = b.vertex(tip, n, C(1.12f, 1.12f, 1.12f), 1.0f * sw);
        b.tri(bl, br_, mr);
        b.tri(bl, mr, ml);
        b.tri(ml, mr, tp);
    }
    return b.data;
}

// ------------------------------------------------------------------ FLORES
MeshData flower(int variant) {
    Builder b;
    Rng rng(321u + uint32_t(variant) * 41u);
    const Vec3 petals[3] = {C(0.98f, 0.97f, 0.92f), C(1.0f, 0.85f, 0.25f), C(0.98f, 0.55f, 0.70f)};
    const int count = 3;
    for (int k = 0; k < count; ++k) {
        float a = rng.range(0.0f, 2.0f * kPi), r = rng.range(0.05f, 0.25f);
        Vec3 base(std::cos(a) * r, 0, std::sin(a) * r);
        float h = rng.range(0.32f, 0.5f);
        Vec3 top = base + Vec3(0, h, 0);
        // caule
        Vec3 sd(0.015f, 0, 0);
        uint32_t s0 = b.vertex(base - sd, Vec3(0, 1, 0), C(0.30f, 0.55f, 0.22f), 0.0f);
        uint32_t s1 = b.vertex(base + sd, Vec3(0, 1, 0), C(0.30f, 0.55f, 0.22f), 0.0f);
        uint32_t s2 = b.vertex(top + sd, Vec3(0, 1, 0), C(0.40f, 0.68f, 0.28f), 0.9f);
        uint32_t s3 = b.vertex(top - sd, Vec3(0, 1, 0), C(0.40f, 0.68f, 0.28f), 0.9f);
        b.tri(s0, s1, s2);
        b.tri(s0, s2, s3);
        // folhas do caule
        b.leaf(base + Vec3(0, h * 0.3f, 0), normalize(Vec3(std::cos(a + 1.0f), 0.5f, std::sin(a + 1.0f))), Vec3(0, 1, 0) , 0.16f, 0.06f,
               Vec3(0, 1, 0), C(0.25f, 0.5f, 0.2f), C(0.45f, 0.72f, 0.3f), 0.3f, 0.5f);
        // petalas
        for (int p = 0; p < 5; ++p) {
            float pa = float(p) * 2.0f * kPi / 5.0f;
            Vec3 dir = normalize(Vec3(std::cos(pa), 0.3f, std::sin(pa)));
            Vec3 side(-std::sin(pa), 0, std::cos(pa));
            b.leaf(top, dir, side, 0.1f, 0.075f, Vec3(0, 1, 0), petals[variant] * 0.92f, petals[variant], 0.9f, 1.0f);
        }
        // miolo
        b.leaf(top + Vec3(0, 0.01f, 0), Vec3(0, 1, 0), Vec3(1, 0, 0), 0.035f, 0.05f, Vec3(0, 1, 0), C(0.95f, 0.75f, 0.2f), C(1.0f, 0.85f, 0.3f), 0.9f, 1.0f);
    }
    return b.data;
}

// ------------------------------------------------------------------ SAMAMBAIA
MeshData fern(int variant) {
    Builder b;
    Rng rng(611u + uint32_t(variant) * 37u);
    const int fronds = variant == 0 ? 9 : 7;
    const float L = variant == 0 ? 1.15f : 1.45f;
    const Vec3 dark = C(0.07f, 0.36f, 0.26f), tip = variant == 0 ? C(0.56f, 0.88f, 0.26f) : C(0.40f, 0.82f, 0.40f);
    for (int f = 0; f < fronds; ++f) {
        float a = float(f) * 2.0f * kPi / float(fronds) + rng.range(-0.25f, 0.25f);
        Vec3 hdir(std::cos(a), 0, std::sin(a)), side(-std::sin(a), 0, std::cos(a));
        float len = L * rng.range(0.8f, 1.15f), w = 0.20f * rng.range(0.85f, 1.2f);
        const int n = 7;
        uint32_t prevL = 0, prevR = 0;
        for (int j = 0; j <= n; ++j) {
            float s = float(j) / float(n);
            Vec3 c = hdir * (len * s * 0.85f) + Vec3(0, std::sin(s * kPi * 0.75f) * len * 0.50f * (1.0f - 0.25f * s) + 0.05f, 0);
            float taper = std::sin(std::min(s * 1.15f, 1.0f) * kPi) * (j % 2 == 0 ? 1.0f : 0.55f);  // recortes de folíolos
            Vec3 nrm = normalize(Vec3(0, 1, 0) + hdir * 0.25f);
            Vec3 col = lerp(dark, tip, s);
            uint32_t l = b.vertex(c - side * (w * taper), nrm, col, 0.9f * s);
            uint32_t r = b.vertex(c + side * (w * taper), nrm, col, 0.9f * s);
            if (j > 0) { b.tri(prevL, prevR, r); b.tri(prevL, r, l); }  // folha dupla face (a samambaia e desenhada sem culling)
            prevL = l; prevR = r;
        }
    }
    return b.data;
}

// ------------------------------------------------------------------ COGUMELOS
MeshData mushroom(int variant) {
    Builder b;
    Rng rng(733u + uint32_t(variant) * 53u);
    const Vec3 cap = variant == 0 ? C(0.92f, 0.22f, 0.20f) : C(0.98f, 0.62f, 0.22f);
    const Vec3 stem = C(0.97f, 0.93f, 0.82f), spot = C(1.0f, 0.99f, 0.95f);
    const int count = 3;
    for (int m = 0; m < count; ++m) {
        float a = float(m) * 2.1f + rng.range(0.0f, 0.5f), r = m == 0 ? 0.0f : rng.range(0.14f, 0.26f);
        float sz = m == 0 ? 1.0f : rng.range(0.55f, 0.8f);
        Vec3 base(std::cos(a) * r, 0.0f, std::sin(a) * r);
        float h = 0.20f * sz, R = 0.15f * sz;
        std::vector<Vec3> pts = {base, base + Vec3(0.01f, h * 0.5f, 0), base + Vec3(0.0f, h, 0)};
        b.tube(pts, {0.045f * sz, 0.035f * sz, 0.04f * sz}, 7, stem * 0.92f, stem, false);
        // calota (meia esfera achatada)
        const int seg = 10, rings = 4;
        std::vector<uint32_t> idx;
        for (int i = 0; i <= rings; ++i) {
            float th = float(i) / float(rings) * kPi * 0.5f;
            for (int j = 0; j < seg; ++j) {
                float ph = 2.0f * kPi * float(j) / float(seg);
                Vec3 d(std::cos(th) * std::cos(ph), std::sin(th), std::cos(th) * std::sin(ph));
                Vec3 pos = base + Vec3(0, h, 0) + Vec3(d.x * R, d.y * R * 0.7f - 0.01f, d.z * R);
                idx.push_back(b.vertex(pos, normalize(d), cap * (0.85f + 0.15f * float(i) / float(rings)), 0.0f));
            }
        }
        for (int i = 0; i < rings; ++i)
            for (int j = 0; j < seg; ++j) {
                uint32_t p0 = idx[i * seg + j], p1 = idx[i * seg + (j + 1) % seg], p2 = idx[(i + 1) * seg + j], p3 = idx[(i + 1) * seg + (j + 1) % seg];
                b.tri(p0, p2, p1);
                b.tri(p1, p2, p3);
            }
        for (int k = 0; k < 4; ++k) {  // pintas brancas
            float pa = float(k) * 1.57f + rng.range(0.0f, 0.5f), th = rng.range(0.45f, 1.0f);
            Vec3 d(std::cos(th) * std::cos(pa), std::sin(th), std::cos(th) * std::sin(pa));
            Vec3 pos = base + Vec3(0, h, 0) + Vec3(d.x * R, d.y * R * 0.7f - 0.01f, d.z * R) + d * 0.006f;
            Vec3 sd = normalize(cross(d, Vec3(0, 1, 0)));
            b.leaf(pos, normalize(cross(sd, d)), sd, 0.045f * sz, 0.04f * sz, d, spot, spot, 0.0f, 0.0f);
        }
    }
    return b.data;
}

// ------------------------------------------------------------------ TRONCO CAIDO
namespace {
float logLength(int variant) { return variant == 0 ? 3.6f : 2.4f; }
float logRadius(int variant) { return variant == 0 ? 0.36f : 0.46f; }
}  // namespace

MeshData fallenLog(int variant) {
    Builder b;
    Rng rng(851u + uint32_t(variant) * 61u);
    const float L = logLength(variant), R = logRadius(variant);
    const int n = 6;
    std::vector<Vec3> pts;
    std::vector<float> radii;
    for (int i = 0; i < n; ++i) {
        float s = float(i) / float(n - 1);
        pts.push_back(Vec3(-L * 0.5f + L * s, R * 0.92f + 0.03f * std::sin(s * 5.0f), 0.04f * std::sin(s * 3.0f)));
        radii.push_back(R * (1.0f - 0.18f * s) * (i == 0 || i == n - 1 ? 0.97f : 1.0f));
    }
    b.tube(pts, radii, 9, C(0.40f, 0.28f, 0.20f), C(0.50f, 0.36f, 0.26f), false);
    // pontas: madeira clara cortada (uma delas "quebrada" em ponta)
    for (int e = 0; e < 2; ++e) {
        Vec3 c = pts[e == 0 ? 0 : n - 1];
        float rr = radii[e == 0 ? 0 : n - 1], dir = e == 0 ? -1.0f : 1.0f;
        Vec3 nrm(dir, 0, 0);
        uint32_t ctr = b.vertex(c + Vec3(dir * (variant == 1 && e == 1 ? 0.18f : 0.0f), 0, 0), nrm, C(0.88f, 0.74f, 0.52f), 0.0f);
        std::vector<uint32_t> ring;
        for (int j = 0; j < 9; ++j) {
            float a = 2.0f * kPi * float(j) / 9.0f;
            float jag = variant == 1 && e == 1 ? rng.range(0.0f, 0.22f) : 0.0f;
            ring.push_back(b.vertex(c + Vec3(dir * jag, std::cos(a) * rr, std::sin(a) * rr), nrm, C(0.78f, 0.62f, 0.42f), 0.0f));
        }
        for (int j = 0; j < 9; ++j) {
            if (e == 0) b.tri(ctr, ring[(j + 1) % 9], ring[j]); else b.tri(ctr, ring[j], ring[(j + 1) % 9]);
        }
    }
    // musgo no topo
    for (int k = 0; k < 7; ++k) {
        float s = rng.range(0.1f, 0.9f);
        Vec3 pos = Vec3(-L * 0.5f + L * s, R * 1.75f * 0.97f, rng.range(-0.15f, 0.15f));
        float a = rng.range(0.0f, 6.28f);
        Vec3 dir(std::cos(a) * 0.7f, 0.5f, std::sin(a) * 0.7f);
        b.leaf(pos - Vec3(0, 0.12f, 0), normalize(dir), Vec3(0, 0, 1), 0.34f, 0.26f, normalize(Vec3(0, 1, 0) + dir * 0.3f),
               C(0.10f, 0.42f, 0.24f), C(0.52f, 0.86f, 0.28f), 0.0f, 0.0f);
    }
    return b.data;
}

std::vector<LocalCircle> logColliders(int variant) {
    const float L = logLength(variant), R = logRadius(variant);
    std::vector<LocalCircle> out;
    const int n = int(std::ceil(L / (R * 1.4f)));
    for (int i = 0; i < n; ++i) {
        float s = n == 1 ? 0.5f : float(i) / float(n - 1);
        out.push_back({-L * 0.5f + R + (L - 2.0f * R) * s, 0.0f, R * 1.1f, R * 2.0f});
    }
    return out;
}

// ------------------------------------------------------------------ JOGADOR
MeshData playerCapsule() {
    Builder b;
    const float R = 0.4f, H = 1.8f;
    const int seg = 16, hemi = 6;
    struct Ring { float y, rr, ny; };
    std::vector<Ring> rings;
    for (int k = 0; k <= hemi; ++k) {
        float th = -kPi * 0.5f + float(k) * (kPi * 0.5f) / float(hemi);
        rings.push_back({R + R * std::sin(th), R * std::cos(th), std::sin(th)});
    }
    for (int k = 0; k <= hemi; ++k) {
        float th = float(k) * (kPi * 0.5f) / float(hemi);
        rings.push_back({H - R + R * std::sin(th), R * std::cos(th), std::sin(th)});
    }
    const uint32_t base = 0;
    for (const Ring& r : rings) {
        float ny = r.ny, nr = std::sqrt(std::fmax(0.0f, 1.0f - ny * ny));
        Vec3 col = lerp(C(0.86f, 0.38f, 0.22f), C(0.99f, 0.62f, 0.32f), clampf(r.y / H, 0, 1));
        for (int j = 0; j < seg; ++j) {
            float a = 2.0f * kPi * float(j) / float(seg);
            b.vertex(Vec3(r.rr * std::cos(a), r.y, -r.rr * std::sin(a)), Vec3(nr * std::cos(a), ny, -nr * std::sin(a)), col, 0.0f);
        }
    }
    const int n = int(rings.size());
    for (int i = 0; i < n - 1; ++i)
        for (int j = 0; j < seg; ++j) {
            uint32_t a = base + i * seg + j, bb = base + i * seg + (j + 1) % seg;
            uint32_t c = base + (i + 1) * seg + j, d = base + (i + 1) * seg + (j + 1) % seg;
            b.tri(a, bb, c);
            b.tri(bb, d, c);
        }
    // viseira (frente = +z) e mochila (costas)
    b.box(Vec3(-0.2f, 1.15f, 0.30f), Vec3(0.2f, 1.4f, 0.43f), C(0.10f, 0.18f, 0.30f), C(0.25f, 0.40f, 0.60f));
    b.box(Vec3(-0.22f, 0.75f, -0.52f), Vec3(0.22f, 1.35f, -0.3f), C(0.36f, 0.26f, 0.18f), C(0.46f, 0.34f, 0.24f));
    return b.data;
}

MeshData shadowDisc() {
    Builder b;
    const int seg = 20;
    uint32_t c = b.vertex(Vec3(0, 0, 0), Vec3(0, 1, 0), C(0, 0, 0), 0.0f);
    for (int i = 0; i <= seg; ++i) {
        float a = 2.0f * kPi * float(i) / float(seg);
        b.vertex(Vec3(std::cos(a) * 0.6f, 0, std::sin(a) * 0.6f), Vec3(0, 1, 0), C(0, 0, 0), 0.0f);
    }
    for (int i = 0; i < seg; ++i) b.tri(c, c + 2 + i, c + 1 + i);
    return b.data;
}

MeshData buildModel(int category, int variant, bool lod) {
    switch (category) {
        case kTree: return broadleafTree(variant, lod);
        case kPalm: return palmTree(variant);
        case kRock: return rock(variant);
        case kBush: return bush(variant);
        case kHouse: return house(variant);
        case kGrass: return grassTuft(variant);
        case kFlower: return flower(variant);
        case kFern: return fern(variant);
        case kMushroom: return mushroom(variant);
        default: return fallenLog(variant);
    }
}

}  // namespace models
}  // namespace br
