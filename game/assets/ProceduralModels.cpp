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

// Nuvem de folhas "estilo anime": muitas folhas em formato de pipa, com normais suavizadas
// para fora do centro (sombreamento macio e arredondado, silhueta recortada de folhas).
void addLeafClump(Builder& b, Rng& rng, const Vec3& center, float radius, int count, float leafLen,
                  const Vec3& dark, const Vec3& mid, const Vec3& light, const Vec3& canopyCenter,
                  float aoLow, float aoHigh, float swayScale) {
    const float hueShift = rng.range(0.0f, 0.3f);
    for (int i = 0; i < count; ++i) {
        Vec3 d = rng.unitSphere();
        if (d.y < -0.2f) d.y = -d.y * 0.5f;  // menos folhas viradas para baixo
        d = normalize(d);
        float rr = radius * rng.range(0.55f, 1.0f);
        Vec3 pos = center + d * rr;
        Vec3 dir = normalize(d + Vec3(0, -0.2f, 0) + rng.unitSphere() * 0.35f);
        Vec3 side = cross(dir, rng.unitSphere());
        if (length(side) < 1e-3f) side = Vec3(1, 0, 0);
        side = normalize(side);
        float len = leafLen * rng.range(0.85f, 1.3f);
        float width = len * 0.58f;

        Vec3 n1 = normalize(pos - center), n2 = normalize(pos - canopyCenter);
        Vec3 n = normalize(n1 * 0.5f + n2 * 0.5f + Vec3(0, 0.2f, 0));

        float ao = lerpf(0.60f, 1.0f, smoothstepf(aoLow, aoHigh, pos.y)) * lerpf(0.82f, 1.0f, rr / radius);
        float jitter = rng.range(0.93f, 1.07f);
        Vec3 cb = lerp(dark, mid, clampf(ao, 0, 1)) * (ao * jitter);
        Vec3 ct = lerp(mid, light, clampf(0.35f + 0.65f * ao + hueShift * 0.3f, 0, 1)) * jitter;
        float h01 = clampf(pos.y / (aoHigh + 1.0f), 0.2f, 1.0f);
        b.leaf(pos, dir, side, len, width, n, cb, ct, 0.25f * swayScale * h01, 0.85f * swayScale * h01);
    }
}

}  // namespace

// ------------------------------------------------------------------ ARVORE
MeshData broadleafTree(int variant) {
    Builder b;
    Rng rng(1234u + uint32_t(variant) * 911u);
    static const Vec3 dark[4] = {C(0.16f, 0.44f, 0.20f), C(0.24f, 0.48f, 0.17f), C(0.12f, 0.40f, 0.30f), C(0.66f, 0.32f, 0.46f)};
    static const Vec3 mid[4] = {C(0.34f, 0.68f, 0.26f), C(0.50f, 0.72f, 0.22f), C(0.26f, 0.62f, 0.42f), C(0.93f, 0.60f, 0.72f)};
    static const Vec3 light[4] = {C(0.66f, 0.88f, 0.36f), C(0.84f, 0.92f, 0.38f), C(0.56f, 0.84f, 0.54f), C(1.00f, 0.88f, 0.92f)};

    const float trunkH = 3.4f + rng.range(0.0f, 1.2f);
    const float bendA = rng.range(0.0f, 2.0f * kPi), bend = rng.range(0.2f, 0.55f);
    std::vector<Vec3> pts;
    const std::vector<float> radii = {0.60f, 0.40f, 0.33f, 0.28f, 0.23f, 0.19f, 0.15f};
    for (int i = 0; i < 7; ++i) {
        float t = float(i) / 6.0f;
        pts.push_back(Vec3(std::cos(bendA) * bend * t * t * 2.0f, trunkH * t, std::sin(bendA) * bend * t * t * 2.0f));
    }
    b.tube(pts, radii, 8, C(0.38f, 0.27f, 0.20f), C(0.56f, 0.41f, 0.29f), false);

    const Vec3 top = pts.back();
    struct Clump { Vec3 c; float r; };
    std::vector<Clump> clumps;
    clumps.push_back({top + Vec3(0, 1.5f, 0), 2.7f});
    for (int k = 0; k < 5; ++k) {
        float a = float(k) * 2.0f * kPi / 5.0f + rng.range(-0.4f, 0.4f), rad = rng.range(1.7f, 2.4f);
        clumps.push_back({top + Vec3(std::cos(a) * rad, rng.range(0.1f, 1.0f), std::sin(a) * rad), rng.range(1.7f, 2.1f)});
    }
    // galhos ate as nuvens laterais
    for (size_t k = 1; k < clumps.size(); ++k) {
        Vec3 from = pts[3];
        Vec3 to = lerp(top, clumps[k].c, 0.85f);
        std::vector<Vec3> bp = {from, lerp(from, to, 0.5f) + Vec3(0, 0.35f, 0), to};
        b.tube(bp, {0.16f, 0.11f, 0.07f}, 6, C(0.40f, 0.29f, 0.21f), C(0.50f, 0.37f, 0.27f), false);
    }
    const Vec3 canopyCenter = top + Vec3(0, 1.6f, 0);
    for (const Clump& cl : clumps)
        addLeafClump(b, rng, cl.c, cl.r, 44, 0.95f * (cl.r / 2.2f), dark[variant], mid[variant], light[variant],
                     canopyCenter, trunkH - 0.5f, trunkH + 3.8f, 1.0f);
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
                Vec3 cb = C(0.18f, 0.46f, 0.20f) * (0.8f + 0.2f * s), ct = C(0.58f, 0.82f, 0.30f);
                b.leaf(fp[j], dir, leafSide, len, 0.34f, n, cb, ct, 0.3f * s, 0.9f);
            }
        }
    }
    return b.data;
}

// ------------------------------------------------------------------ PEDRAS
namespace {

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

MeshData rock(int variant) {
    Builder b;
    Rng rng(4242u + uint32_t(variant) * 57u);
    switch (variant) {
        case 0: addRockBlob(b, rng, Vec3(0, 0.25f, 0), 1.0f, Vec3(1.0f, 0.8f, 0.95f), true); break;
        case 1: addRockBlob(b, rng, Vec3(0, 0.2f, 0), 1.0f, Vec3(1.45f, 0.5f, 1.0f), true); break;
        case 2: addRockBlob(b, rng, Vec3(0, 0.45f, 0), 0.9f, Vec3(0.75f, 1.2f, 0.8f), false); break;
        default:
            addRockBlob(b, rng, Vec3(0, 0.25f, 0), 0.9f, Vec3(1.0f, 0.8f, 1.0f), true);
            addRockBlob(b, rng, Vec3(1.0f, 0.12f, 0.4f), 0.55f, Vec3(1.0f, 0.8f, 0.9f), false);
            addRockBlob(b, rng, Vec3(-0.8f, 0.1f, 0.7f), 0.42f, Vec3(1.0f, 0.7f, 1.0f), true);
            break;
    }
    return b.data;
}

// ------------------------------------------------------------------ ARBUSTO
MeshData bush(int variant) {
    Builder b;
    Rng rng(999u + uint32_t(variant) * 17u);
    const Vec3 dark = variant == 1 ? C(0.16f, 0.44f, 0.22f) : C(0.18f, 0.46f, 0.20f);
    const Vec3 mid = C(0.36f, 0.66f, 0.26f), light = variant == 1 ? C(1.0f, 0.62f, 0.76f) : C(0.68f, 0.88f, 0.38f);
    const Vec3 cc(0, 0.55f, 0);
    const Vec3 centers[3] = {Vec3(0, 0.55f, 0), Vec3(0.6f, 0.4f, 0.3f), Vec3(-0.55f, 0.42f, -0.2f)};
    for (const Vec3& c : centers) addLeafClump(b, rng, c, 0.75f, 24, 0.5f, dark, mid, light, cc, 0.0f, 1.4f, 0.8f);
    return b.data;
}

// ------------------------------------------------------------------ CASAS
MeshData house(int v) {
    Builder b;
    const float hw = kHouseHalfW[v], hd = kHouseHalfD[v], wallH = kHouseWall[v];
    const Vec3 plaster[3] = {C(0.97f, 0.92f, 0.82f), C(0.86f, 0.93f, 0.96f), C(0.78f, 0.58f, 0.38f)};
    const Vec3 roofC[3] = {C(0.82f, 0.32f, 0.24f), C(0.30f, 0.54f, 0.68f), C(0.80f, 0.50f, 0.24f)};
    const Vec3 wood = C(0.42f, 0.27f, 0.18f), stone = C(0.58f, 0.57f, 0.55f), white = C(0.97f, 0.96f, 0.92f);
    const Vec3 glass = C(0.35f, 0.58f, 0.78f);

    // fundacao de pedra (desce para esconder o desnivel do terreno)
    b.box(Vec3(-hw - 0.15f, -1.8f, -hd - 0.15f), Vec3(hw + 0.15f, 0.3f, hd + 0.15f), stone, stone * 1.05f);
    // paredes
    b.box(Vec3(-hw, 0.3f, -hd), Vec3(hw, wallH, hd), plaster[v], plaster[v]);
    // estrutura de madeira: quatro pilares e viga superior
    const float p = 0.12f;
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            b.box(Vec3(sx * hw - p * 1.4f, 0.3f, sz * hd - p * 1.4f), Vec3(sx * hw + p * 1.4f, wallH, sz * hd + p * 1.4f), wood, wood);
    b.box(Vec3(-hw - 0.05f, wallH - 0.22f, hd - 0.04f), Vec3(hw + 0.05f, wallH - 0.05f, hd + 0.06f), wood, wood);
    b.box(Vec3(-hw - 0.05f, wallH - 0.22f, -hd - 0.06f), Vec3(hw + 0.05f, wallH - 0.05f, -hd + 0.04f), wood, wood);
    b.box(Vec3(hw - 0.04f, wallH - 0.22f, -hd), Vec3(hw + 0.06f, wallH - 0.05f, hd), wood, wood);
    b.box(Vec3(-hw - 0.06f, wallH - 0.22f, -hd), Vec3(-hw + 0.04f, wallH - 0.05f, hd), wood, wood);
    if (v == 2)  // cabana de tabuas: vigas horizontais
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
    b.flatQuad(Vec3(xl, eaveY - 0.08f, zf), Vec3(xl, ridgeH - 0.08f, 0), Vec3(xr, ridgeH - 0.08f, 0), Vec3(xr, eaveY - 0.08f, zf), wood * 0.8f);
    b.flatQuad(Vec3(xr, eaveY - 0.08f, -zf), Vec3(xr, ridgeH - 0.08f, 0), Vec3(xl, ridgeH - 0.08f, 0), Vec3(xl, eaveY - 0.08f, -zf), wood * 0.8f);
    // empenas (triangulos nas pontas)
    float apex = ridgeH + (eaveY - ridgeH) * (hd / zf) - 0.03f;
    b.flatTri(Vec3(-hw, wallH, hd), Vec3(hw, wallH, hd), Vec3(0, apex, hd), plaster[v] * 0.98f);
    b.flatTri(Vec3(hw, wallH, -hd), Vec3(-hw, wallH, -hd), Vec3(0, apex, -hd), plaster[v] * 0.9f);
    // cumeeira e chamine
    b.box(Vec3(xl, ridgeH - 0.06f, -0.14f), Vec3(xr, ridgeH + 0.12f, 0.14f), roofC[v] * 0.8f, roofC[v] * 0.9f);
    b.box(Vec3(hw * 0.45f, wallH - 0.5f, -hd * 0.35f - 0.35f), Vec3(hw * 0.45f + 0.7f, ridgeH + 0.9f, -hd * 0.35f + 0.35f),
          C(0.62f, 0.36f, 0.29f), C(0.40f, 0.24f, 0.20f));
    b.box(Vec3(hw * 0.45f - 0.08f, ridgeH + 0.9f, -hd * 0.35f - 0.43f), Vec3(hw * 0.45f + 0.78f, ridgeH + 1.05f, -hd * 0.35f + 0.43f),
          stone * 0.85f, stone * 0.9f);

    // porta com moldura, macaneta e degrau
    b.box(Vec3(-0.58f, 0.3f, hd - 0.02f), Vec3(0.58f, 2.18f, hd + 0.06f), white, white);
    b.box(Vec3(-0.46f, 0.3f, hd + 0.03f), Vec3(0.46f, 2.06f, hd + 0.11f), wood * 1.05f, wood * 1.1f);
    b.box(Vec3(0.28f, 1.1f, hd + 0.11f), Vec3(0.38f, 1.2f, hd + 0.17f), C(0.95f, 0.80f, 0.30f), C(0.95f, 0.80f, 0.30f));
    b.box(Vec3(-0.9f, 0.0f, hd), Vec3(0.9f, 0.32f, hd + 0.8f), stone, stone * 1.1f);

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

MeshData buildModel(int category, int variant) {
    switch (category) {
        case kTree: return broadleafTree(variant);
        case kPalm: return palmTree(variant);
        case kRock: return rock(variant);
        case kBush: return bush(variant);
        case kHouse: return house(variant);
        case kGrass: return grassTuft(variant);
        default: return flower(variant);
    }
}

}  // namespace models
}  // namespace br
