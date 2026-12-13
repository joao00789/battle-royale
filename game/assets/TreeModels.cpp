#include <algorithm>
#include <cmath>
#include <map>
#include <array>
#include "assets/ModelParts.h"

namespace br {
namespace models {

namespace {

struct Ico { std::vector<Vec3> v; std::vector<std::array<int, 3>> f; };

Ico makeIco(int subdiv) {
    const float t = (1.0f + std::sqrt(5.0f)) * 0.5f;
    Ico m;
    m.v = {normalize(Vec3(-1, t, 0)), normalize(Vec3(1, t, 0)), normalize(Vec3(-1, -t, 0)), normalize(Vec3(1, -t, 0)),
           normalize(Vec3(0, -1, t)), normalize(Vec3(0, 1, t)), normalize(Vec3(0, -1, -t)), normalize(Vec3(0, 1, -t)),
           normalize(Vec3(t, 0, -1)), normalize(Vec3(t, 0, 1)), normalize(Vec3(-t, 0, -1)), normalize(Vec3(-t, 0, 1))};
    m.f = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
           {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    for (int s = 0; s < subdiv; ++s) {
        std::map<uint64_t, int> cache;
        auto mid = [&](int a, int b) {
            uint64_t key = (uint64_t(std::min(a, b)) << 32) | uint64_t(std::max(a, b));
            auto it = cache.find(key);
            if (it != cache.end()) return it->second;
            m.v.push_back(normalize((m.v[a] + m.v[b]) * 0.5f));
            cache[key] = int(m.v.size()) - 1;
            return int(m.v.size()) - 1;
        };
        std::vector<std::array<int, 3>> nf;
        for (const auto& tri : m.f) {
            int ab = mid(tri[0], tri[1]), bc = mid(tri[1], tri[2]), ca = mid(tri[2], tri[0]);
            nf.push_back({tri[0], ab, ca}); nf.push_back({tri[1], bc, ab}); nf.push_back({tri[2], ca, bc}); nf.push_back({ab, bc, ca});
        }
        m.f = nf;
    }
    return m;
}

const FoliagePalette kPal[7] = {
    {C(0.10f, 0.33f, 0.24f), C(0.20f, 0.52f, 0.25f), C(0.42f, 0.72f, 0.28f), C(0.78f, 0.90f, 0.34f)},  // 0 verde profundo + limao
    {C(0.12f, 0.36f, 0.22f), C(0.26f, 0.55f, 0.22f), C(0.52f, 0.76f, 0.26f), C(0.86f, 0.92f, 0.36f)},  // 1
    {C(0.08f, 0.30f, 0.26f), C(0.16f, 0.48f, 0.30f), C(0.36f, 0.70f, 0.36f), C(0.70f, 0.90f, 0.46f)},  // 2 azulada
    {C(0.14f, 0.38f, 0.20f), C(0.30f, 0.58f, 0.20f), C(0.58f, 0.78f, 0.24f), C(0.92f, 0.94f, 0.38f)},  // 3 mais clara
    {C(0.11f, 0.34f, 0.22f), C(0.22f, 0.50f, 0.22f), C(0.46f, 0.72f, 0.26f), C(0.82f, 0.90f, 0.32f)},  // 4
    {C(0.07f, 0.26f, 0.20f), C(0.14f, 0.42f, 0.22f), C(0.30f, 0.62f, 0.26f), C(0.64f, 0.84f, 0.32f)},  // 5 densa e escura
    {C(0.62f, 0.30f, 0.44f), C(0.90f, 0.56f, 0.70f), C(1.00f, 0.76f, 0.84f), C(1.00f, 0.92f, 0.94f)},  // 6 cerejeira
};

}  // namespace

void addFoliagePuff(Builder& b, Rng& rng, const Vec3& center, const Vec3& radii, const FoliagePalette& pal, int lod,
                    float cardSize, float swayScale, float yBase, float yTop) {
    Ico ico = makeIco(lod == 0 ? 1 : 0);
    const Vec3 up(0, 1, 0);
    // ---- miolo fechado: malha de normais suaves (sombreamento macio e arredondado) ----
    std::vector<float> disp(ico.v.size());
    for (float& d : disp) d = 1.0f + (rng.uniform() - 0.5f) * 0.22f;
    const uint32_t base = uint32_t(b.data.vertices.size());
    for (size_t i = 0; i < ico.v.size(); ++i) {
        Vec3 d = ico.v[i];
        Vec3 p = center + Vec3(d.x * radii.x, d.y * radii.y, d.z * radii.z) * (disp[i] * 0.92f);
        Vec3 n = normalize(d * 0.75f + up * 0.35f);
        float t = clampf((p.y - yBase) / (yTop - yBase), 0.0f, 1.0f) * 0.55f + clampf(n.y * 0.5f + 0.5f, 0.0f, 1.0f) * 0.45f;
        float sway = swayScale * clampf((p.y - yBase) / (yTop - yBase), 0.1f, 1.0f) * 0.6f;
        b.vertex(p, n, foliageColor(pal, t * 0.85f), sway);
    }
    for (const auto& f : ico.f) b.tri(base + uint32_t(f[0]), base + uint32_t(f[1]), base + uint32_t(f[2]));

    // ---- folhas em recorte sobre a superficie ----
    int cards = lod == 0 ? int(58.0f + radii.x * 38.0f) : int(8.0f + radii.x * 4.0f);
    for (int i = 0; i < cards; ++i) {
        Vec3 d = rng.unitSphere();
        if (d.y < -0.1f) d.y = -d.y * 0.4f;        // menos folhas viradas para baixo
        else if (rng.uniform() < 0.35f) d.y += 0.5f;  // mais folhas claras no topo (realce amarelo-limao)
        d = normalize(d);
        Vec3 pos = center + Vec3(d.x * radii.x, d.y * radii.y, d.z * radii.z) * rng.range(0.90f, 1.02f);
        Vec3 n = normalize(d * 0.7f + up * 0.45f);   // normal suavizada: a folha recebe a luz do volume inteiro
        Vec3 dir = normalize(d * 0.8f + Vec3(0, 0.15f, 0) + rng.unitSphere() * 0.30f);
        Vec3 side = cross(dir, rng.unitSphere());
        if (length(side) < 1e-3f) side = Vec3(1, 0, 0);
        side = normalize(side);
        float len = cardSize * rng.range(0.8f, 1.35f);
        float tone = clampf((pos.y - yBase) / (yTop - yBase), 0.0f, 1.0f) * 0.55f + clampf(n.y * 0.5f + 0.5f, 0, 1) * 0.5f + rng.range(-0.10f, 0.12f);
        Vec3 cb = foliageColor(pal, tone * 0.85f), ct = foliageColor(pal, tone + 0.14f);
        float h01 = clampf((pos.y - yBase) / (yTop - yBase), 0.1f, 1.0f);
        b.leaf(pos - dir * (len * 0.25f), dir, side, len, len * 0.78f, n, cb, ct, 0.4f * swayScale * h01, 0.9f * swayScale * h01);
    }
}

namespace {

struct TreeSpec {
    float trunkH, baseR, bend;
    int puffs;
    float crownR, spread, squash;
    float scaleVertical;  // alonga as copas na vertical (arvore alta)
    int pal;
};

const TreeSpec kTrees[7] = {
    {3.6f, 0.62f, 0.35f, 6, 2.3f, 2.0f, 0.85f, 1.00f, 0},   // 0 grande redonda
    {5.6f, 0.50f, 0.25f, 5, 1.45f, 0.85f, 1.00f, 1.35f, 1},  // 1 alta e estreita
    {3.0f, 0.70f, 0.40f, 7, 2.1f, 3.3f, 0.70f, 0.85f, 2},   // 2 copa larga
    {2.1f, 0.38f, 0.20f, 4, 1.35f, 1.1f, 0.90f, 1.00f, 3},  // 3 pequena
    {3.4f, 0.55f, 1.70f, 5, 1.9f, 1.7f, 0.85f, 1.00f, 4},   // 4 tronco torto
    {3.4f, 0.66f, 0.30f, 9, 2.4f, 2.4f, 0.90f, 1.05f, 5},   // 5 densa
    {3.3f, 0.58f, 0.45f, 6, 2.1f, 2.0f, 0.85f, 1.00f, 6},   // 6 cerejeira
};

}  // namespace

MeshData broadleafTree(int variant, int lod) {
    const TreeSpec& sp = kTrees[variant % 7];
    Builder b;
    Rng rng(1234u + uint32_t(variant) * 911u);
    const FoliagePalette& pal = kPal[sp.pal];
    const float bendA = rng.range(0.0f, 2.0f * kPi);
    const int seg = lod == 0 ? 8 : 5;

    // tronco irregular: curva suave, espessura variavel
    std::vector<Vec3> pts;
    std::vector<float> radii;
    const int n = 7;
    for (int i = 0; i < n; ++i) {
        float t = float(i) / float(n - 1);
        float wob = std::sin(t * 7.0f + float(variant)) * 0.07f;
        pts.push_back(Vec3(std::cos(bendA) * sp.bend * t * t * 1.5f + wob, sp.trunkH * t, std::sin(bendA) * sp.bend * t * t * 1.5f - wob));
        radii.push_back(sp.baseR * (1.0f - 0.62f * t) * (i == 0 ? 1.25f : 1.0f) * (1.0f + 0.06f * std::sin(t * 11.0f)));
    }
    const Vec3 woodA = C(0.40f, 0.29f, 0.21f), woodB = C(0.60f, 0.45f, 0.32f);
    b.tube(pts, radii, seg, woodA, woodB, false);
    // raizes na base
    if (lod == 0) {
        int roots = 4;
        for (int r = 0; r < roots; ++r) {
            float a = float(r) * 2.0f * kPi / float(roots) + rng.range(-0.4f, 0.4f);
            Vec3 d(std::cos(a), 0, std::sin(a));
            float L = sp.baseR * rng.range(1.5f, 2.2f);
            std::vector<Vec3> rp = {Vec3(0, 0.55f, 0) + d * (sp.baseR * 0.4f), d * (L * 0.65f) + Vec3(0, 0.18f, 0), d * L + Vec3(0, -0.08f, 0)};
            b.tube(rp, {sp.baseR * 0.45f, sp.baseR * 0.3f, sp.baseR * 0.14f}, 5, woodA, woodA * 0.9f, false);
        }
    }
    const Vec3 top = pts.back();
    // galhos ate os volumes da copa (ficam parcialmente visiveis)
    struct Puff { Vec3 c; Vec3 r; };
    std::vector<Puff> puffs;
    Vec3 crown = top + Vec3(0, sp.crownR * 0.55f * sp.scaleVertical, 0);
    puffs.push_back({crown, Vec3(sp.crownR, sp.crownR * sp.squash * sp.scaleVertical, sp.crownR)});
    for (int k = 1; k < sp.puffs; ++k) {
        float a = float(k) * 2.4f + rng.range(-0.3f, 0.3f);
        float ring = sp.spread * rng.range(0.55f, 1.0f);
        float dy = rng.range(-0.25f, 0.85f) * sp.crownR * sp.scaleVertical;
        if (sp.spread < 1.0f) { ring = sp.spread * 0.6f; dy = (float(k) - 2.0f) * sp.crownR * 0.95f; }  // alta e estreita: volumes empilhados
        float rr = sp.crownR * rng.range(0.62f, 0.9f);
        puffs.push_back({top + Vec3(std::cos(a) * ring, sp.crownR * 0.35f + dy, std::sin(a) * ring),
                         Vec3(rr, rr * sp.squash * sp.scaleVertical, rr)});
    }
    if (lod == 0) {
        for (size_t k = 1; k < puffs.size(); ++k) {
            Vec3 from = pts[size_t(n / 2)] , to = lerp(top, puffs[k].c, 0.6f);
            if (length(to - from) < 0.5f) continue;
            std::vector<Vec3> bp = {from, lerp(from, to, 0.5f) + Vec3(0, 0.3f, 0), to};
            float br = sp.baseR * 0.3f;
            b.tube(bp, {br, br * 0.7f, br * 0.4f}, 6, woodA * 1.05f, woodB * 0.95f, false);
        }
    }
    const float yBase = top.y - 0.4f, yTop = top.y + sp.crownR * 2.4f * sp.scaleVertical;
    const float card = lod == 0 ? 0.62f * (sp.crownR / 2.2f) + 0.18f : 1.2f;
    for (const Puff& p : puffs) addFoliagePuff(b, rng, p.c, p.r, pal, lod, card, 1.0f, yBase, yTop);
    return b.data;
}

MeshData palmTree(int variant, int lod) {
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
    b.tube(pts, radii, lod == 0 ? 8 : 5, C(0.62f, 0.48f, 0.34f), C(0.50f, 0.38f, 0.27f), true);
    const Vec3 crown = pts.back();
    const int fronds = lod == 0 ? 10 : 7;
    for (int f = 0; f < fronds; ++f) {
        float a = float(f) * 2.0f * kPi / float(fronds) + rng.range(-0.15f, 0.15f);
        Vec3 hdir(std::cos(a), 0, std::sin(a));
        float L = rng.range(3.0f, 3.8f);
        const int pn = lod == 0 ? 7 : 4;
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
                Vec3 sideDir = normalize(cross(tangent, Vec3(0, 1, 0))) * float(sd);
                Vec3 dir = normalize(tangent * 0.45f + sideDir + Vec3(0, -0.55f, 0));
                Vec3 leafSide = normalize(cross(dir, tangent));
                float len = (lod == 0 ? 1.45f : 2.0f) * (1.0f - 0.45f * s);
                Vec3 n = normalize(Vec3(0, 0.8f, 0) + hdir * 0.3f);
                b.leaf(fp[j], dir, leafSide, len, lod == 0 ? 0.40f : 0.7f, n, C(0.16f, 0.46f, 0.24f) * (0.8f + 0.2f * s), C(0.62f, 0.86f, 0.30f), 0.3f * s, 0.9f);
            }
        }
    }
    return b.data;
}

}  // namespace models
}  // namespace br
