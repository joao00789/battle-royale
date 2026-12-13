#include <algorithm>
#include <cmath>
#include "assets/ModelParts.h"

namespace br {
namespace models {

MeshData bush(int variant, int lod) {
    Builder b;
    Rng rng(999u + uint32_t(variant) * 17u);
    FoliagePalette pal = {C(0.10f, 0.34f, 0.24f), C(0.22f, 0.56f, 0.26f), C(0.46f, 0.76f, 0.28f), C(0.82f, 0.92f, 0.34f)};
    if (variant == 1) pal = {C(0.12f, 0.36f, 0.24f), C(0.28f, 0.58f, 0.26f), C(0.56f, 0.78f, 0.30f), C(1.00f, 0.66f, 0.80f)};  // com flores rosas
    const int count = variant == 2 ? 5 : 3;
    const float R = variant == 2 ? 0.95f : 0.72f;
    for (int i = 0; i < count; ++i) {
        float a = float(i) * 2.4f, d = i == 0 ? 0.0f : R * 0.75f;
        Vec3 c(std::cos(a) * d, R * (i == 0 ? 0.75f : 0.55f), std::sin(a) * d);
        float r = R * (i == 0 ? 1.0f : 0.78f);
        addFoliagePuff(b, rng, c, Vec3(r, r * 0.82f, r), pal, lod, 0.36f, 0.7f, 0.0f, R * 1.8f);
    }
    return b.data;
}

MeshData fern(int variant) {
    Builder b;
    Rng rng(4100u + uint32_t(variant) * 19u);
    const int fronds = variant == 0 ? 9 : 12;
    const float L = variant == 0 ? 0.95f : 1.4f;
    for (int f = 0; f < fronds; ++f) {
        float a = float(f) * 2.0f * kPi / float(fronds) + rng.range(-0.2f, 0.2f);
        Vec3 hd(std::cos(a), 0, std::sin(a));
        float len = L * rng.range(0.8f, 1.15f);
        const int pn = 6;
        std::vector<Vec3> sp;
        for (int j = 0; j < pn; ++j) {
            float s = float(j) / float(pn - 1);
            sp.push_back(hd * (len * s) + Vec3(0, std::sin(s * 2.2f) * len * 0.45f - s * s * len * 0.25f + 0.05f, 0));
        }
        for (int j = 1; j < pn; ++j) {
            Vec3 t = normalize(sp[j] - sp[j - 1]);
            float s = float(j) / float(pn - 1);
            Vec3 sideV = normalize(cross(t, Vec3(0, 1, 0)));
            float ll = 0.34f * len * (1.0f - 0.65f * s) + 0.05f;
            Vec3 n = normalize(Vec3(0, 1, 0) + hd * 0.2f);
            for (int sd = -1; sd <= 1; sd += 2) {
                Vec3 dir = normalize(sideV * float(sd) + t * 0.35f + Vec3(0, -0.15f, 0));
                b.leaf(sp[j], dir, normalize(cross(dir, t)), ll, ll * 0.55f, n, C(0.14f, 0.42f, 0.22f), C(0.56f, 0.82f, 0.30f), 0.3f * s, 0.9f * s + 0.2f);
            }
        }
    }
    return b.data;
}

MeshData mushroom(int variant) {
    Builder b;
    Rng rng(5200u + uint32_t(variant) * 23u);
    const Vec3 caps[3] = {C(0.88f, 0.22f, 0.20f), C(0.72f, 0.46f, 0.28f), C(0.96f, 0.76f, 0.30f)};
    int count = variant == 2 ? 4 : (variant == 1 ? 2 : 3);
    for (int m = 0; m < count; ++m) {
        float a = rng.range(0, 6.28f), r = m == 0 ? 0.0f : rng.range(0.15f, 0.32f);
        Vec3 base(std::cos(a) * r, 0, std::sin(a) * r);
        float s = m == 0 ? 1.0f : rng.range(0.55f, 0.85f);
        float h = 0.22f * s, cr = 0.15f * s;
        b.tube({base, base + Vec3(0, h * 0.5f, 0), base + Vec3(0, h, 0)}, {0.035f * s, 0.03f * s, 0.028f * s}, 6, C(0.96f, 0.92f, 0.82f), C(0.92f, 0.86f, 0.74f), false);
        // chapeu: cupula de 3 aneis
        const int seg = 10;
        uint32_t topV = b.vertex(base + Vec3(0, h + cr * 0.55f, 0), Vec3(0, 1, 0), caps[variant % 3] * 1.1f, 0.0f);
        uint32_t ringA[seg], ringB[seg];
        for (int i = 0; i < seg; ++i) {
            float th = 2.0f * kPi * float(i) / float(seg);
            Vec3 d(std::cos(th), 0, std::sin(th));
            ringA[i] = b.vertex(base + d * (cr * 0.7f) + Vec3(0, h + cr * 0.3f, 0), normalize(d * 0.7f + Vec3(0, 0.7f, 0)), caps[variant % 3], 0.0f);
            ringB[i] = b.vertex(base + d * cr + Vec3(0, h, 0), normalize(d + Vec3(0, 0.2f, 0)), caps[variant % 3] * 0.85f, 0.0f);
        }
        for (int i = 0; i < seg; ++i) {
            int j = (i + 1) % seg;
            b.tri(topV, ringA[j], ringA[i]);
            b.tri(ringA[i], ringA[j], ringB[i]);
            b.tri(ringA[j], ringB[j], ringB[i]);
        }
        // pintinhas brancas
        if (variant == 0) for (int k = 0; k < 3; ++k) {
            float th = rng.range(0, 6.28f), rr = cr * rng.range(0.2f, 0.5f);
            b.leaf(base + Vec3(std::cos(th) * rr, h + cr * 0.52f, std::sin(th) * rr), Vec3(0, 1, 0), Vec3(1, 0, 0), 0.04f * s, 0.04f * s, Vec3(0, 1, 0), C(1, 1, 0.95f), C(1, 1, 0.95f), 0, 0);
        }
    }
    return b.data;
}

static void blade(Builder& b, Rng& rng, const Vec3& base, float h, float w, float lean, const Vec3& cBase, const Vec3& cTip) {
    float f = rng.range(0.0f, kPi);
    Vec3 leanDir(std::cos(lean), 0, std::sin(lean));
    Vec3 side(std::cos(f), 0, std::sin(f));
    Vec3 mid = base + Vec3(0, h * 0.55f, 0) + leanDir * (h * 0.10f);
    Vec3 tip = base + Vec3(0, h, 0) + leanDir * (h * 0.34f);
    Vec3 n(0, 1, 0);
    float sw = h / 0.6f;
    uint32_t bl = b.vertex(base - side * w, n, cBase, 0.0f);
    uint32_t br_ = b.vertex(base + side * w, n, cBase, 0.0f);
    uint32_t ml = b.vertex(mid - side * (w * 0.7f), n, lerp(cBase, cTip, 0.55f), 0.55f * sw);
    uint32_t mr = b.vertex(mid + side * (w * 0.7f), n, lerp(cBase, cTip, 0.55f), 0.55f * sw);
    uint32_t tp = b.vertex(tip, n, cTip, 1.0f * sw);
    b.tri(bl, br_, mr); b.tri(bl, mr, ml); b.tri(ml, mr, tp);
}

MeshData grassTuft(int variant) {
    Builder b;
    Rng rng(500u + uint32_t(variant) * 29u);
    const int blades = variant == 1 ? 14 : (variant == 2 ? 8 : 9);
    const float baseH = variant == 1 ? 0.62f : 0.5f;
    for (int i = 0; i < blades; ++i) {
        float a = rng.range(0.0f, 2.0f * kPi), r = rng.range(0.0f, variant == 1 ? 0.26f : 0.16f);
        blade(b, rng, Vec3(std::cos(a) * r, 0, std::sin(a) * r), baseH * rng.range(0.7f, 1.25f), 0.075f * rng.range(0.85f, 1.2f),
              rng.range(0, 6.28f), C(0.42f, 0.62f, 0.30f), C(1.05f, 1.15f, 0.55f));
    }
    if (variant == 2) {  // grama com florzinhas
        const Vec3 pc[3] = {C(1.0f, 0.97f, 0.9f), C(1.0f, 0.85f, 0.3f), C(1.0f, 0.6f, 0.75f)};
        for (int k = 0; k < 3; ++k) {
            float a = rng.range(0, 6.28f), r = rng.range(0.05f, 0.22f), h = rng.range(0.42f, 0.62f);
            Vec3 bs(std::cos(a) * r, 0, std::sin(a) * r);
            b.tube({bs, bs + Vec3(0, h * 0.5f, 0), bs + Vec3(0, h, 0)}, {0.012f, 0.011f, 0.01f}, 3, C(0.35f, 0.6f, 0.25f), C(0.4f, 0.7f, 0.3f), false);
            for (int p = 0; p < 5; ++p) {
                float pa = float(p) * 2.0f * kPi / 5.0f;
                b.leaf(bs + Vec3(0, h, 0), normalize(Vec3(std::cos(pa), 0.25f, std::sin(pa))), Vec3(-std::sin(pa), 0, std::cos(pa)), 0.09f, 0.075f,
                       Vec3(0, 1, 0), pc[k] * 0.9f, pc[k], 0.9f, 1.0f);
            }
        }
    }
    return b.data;
}

MeshData tallGrass(int variant) {
    Builder b;
    Rng rng(600u + uint32_t(variant) * 31u);
    const int blades = variant == 0 ? 10 : 8;
    for (int i = 0; i < blades; ++i) {
        float a = rng.range(0.0f, 2.0f * kPi), r = rng.range(0.0f, 0.22f);
        blade(b, rng, Vec3(std::cos(a) * r, 0, std::sin(a) * r), rng.range(0.95f, 1.5f), 0.06f, rng.range(0, 6.28f),
              C(0.34f, 0.56f, 0.24f), variant == 0 ? C(0.95f, 1.1f, 0.5f) : C(0.80f, 1.0f, 0.55f));
    }
    return b.data;
}

MeshData flower(int variant) {
    Builder b;
    Rng rng(321u + uint32_t(variant) * 41u);
    const Vec3 petals[3] = {C(0.99f, 0.98f, 0.93f), C(1.0f, 0.85f, 0.25f), C(0.98f, 0.55f, 0.70f)};
    for (int k = 0; k < 3; ++k) {
        float a = rng.range(0.0f, 2.0f * kPi), r = rng.range(0.05f, 0.25f);
        Vec3 base(std::cos(a) * r, 0, std::sin(a) * r);
        float h = rng.range(0.32f, 0.5f);
        Vec3 top = base + Vec3(0, h, 0);
        Vec3 sd(0.015f, 0, 0);
        uint32_t s0 = b.vertex(base - sd, Vec3(0, 1, 0), C(0.30f, 0.55f, 0.22f), 0.0f);
        uint32_t s1 = b.vertex(base + sd, Vec3(0, 1, 0), C(0.30f, 0.55f, 0.22f), 0.0f);
        uint32_t s2 = b.vertex(top + sd, Vec3(0, 1, 0), C(0.40f, 0.68f, 0.28f), 0.9f);
        uint32_t s3 = b.vertex(top - sd, Vec3(0, 1, 0), C(0.40f, 0.68f, 0.28f), 0.9f);
        b.tri(s0, s1, s2); b.tri(s0, s2, s3);
        b.leaf(base + Vec3(0, h * 0.3f, 0), normalize(Vec3(std::cos(a + 1.0f), 0.5f, std::sin(a + 1.0f))), Vec3(0, 1, 0), 0.16f, 0.06f,
               Vec3(0, 1, 0), C(0.25f, 0.5f, 0.2f), C(0.45f, 0.72f, 0.3f), 0.3f, 0.5f);
        for (int p = 0; p < 5; ++p) {
            float pa = float(p) * 2.0f * kPi / 5.0f;
            Vec3 dir = normalize(Vec3(std::cos(pa), 0.3f, std::sin(pa)));
            b.leaf(top, dir, Vec3(-std::sin(pa), 0, std::cos(pa)), 0.11f, 0.085f, Vec3(0, 1, 0), petals[variant] * 0.92f, petals[variant], 0.9f, 1.0f);
        }
        b.leaf(top + Vec3(0, 0.01f, 0), Vec3(0, 1, 0), Vec3(1, 0, 0), 0.035f, 0.05f, Vec3(0, 1, 0), C(0.95f, 0.75f, 0.2f), C(1.0f, 0.85f, 0.3f), 0.9f, 1.0f);
    }
    return b.data;
}

MeshData groundCover(int variant) {
    Builder b;
    Rng rng(7300u + uint32_t(variant) * 37u);
    const Vec3 up(0, 1, 0);
    if (variant == 0) {  // folhas caidas
        const Vec3 cols[4] = {C(0.86f, 0.62f, 0.20f), C(0.78f, 0.42f, 0.16f), C(0.60f, 0.70f, 0.22f), C(0.92f, 0.78f, 0.30f)};
        for (int i = 0; i < 14; ++i) {
            float a = rng.range(0, 6.28f), r = rng.range(0.0f, 0.7f), th = rng.range(0, 6.28f);
            Vec3 c = cols[rng.rangeInt(0, 3)];
            b.leaf(Vec3(std::cos(a) * r, 0.02f + 0.004f * float(i), std::sin(a) * r), Vec3(std::cos(th), 0.03f, std::sin(th)), normalize(Vec3(-std::sin(th), 0.02f, std::cos(th))),
                   0.20f, 0.14f, up, c * 0.9f, c, 0, 0);
        }
    } else if (variant == 1) {  // galhos
        for (int i = 0; i < 4; ++i) {
            float a = rng.range(0, 6.28f), L = rng.range(0.4f, 0.9f), r = rng.range(0, 0.35f);
            Vec3 p(std::cos(a) * r, 0.03f, std::sin(a) * r);
            Vec3 d(std::cos(a * 2.3f), 0.0f, std::sin(a * 2.3f));
            b.tube({p, p + d * (L * 0.5f) + Vec3(0, 0.03f, 0), p + d * L}, {0.025f, 0.02f, 0.012f}, 4, C(0.40f, 0.28f, 0.20f), C(0.52f, 0.38f, 0.26f), false);
        }
    } else if (variant == 2) {  // trevos
        for (int i = 0; i < 6; ++i) {
            float a = rng.range(0, 6.28f), r = rng.range(0.0f, 0.4f);
            Vec3 c(std::cos(a) * r, 0.05f, std::sin(a) * r);
            for (int l = 0; l < 3; ++l) {
                float la = float(l) * 2.094f + a;
                b.leaf(c, normalize(Vec3(std::cos(la), 0.15f, std::sin(la))), Vec3(-std::sin(la), 0, std::cos(la)), 0.12f, 0.12f, up, C(0.22f, 0.55f, 0.24f), C(0.45f, 0.78f, 0.35f), 0.2f, 0.4f);
            }
        }
    } else {  // pedrinhas com plantinhas
        for (int i = 0; i < 4; ++i) {
            float a = rng.range(0, 6.28f), r = rng.range(0.05f, 0.35f), s = rng.range(0.08f, 0.16f);
            Vec3 c(std::cos(a) * r, s * 0.3f, std::sin(a) * r);
            float t = rng.range(0.8f, 1.1f);
            Vec3 col = C(0.60f * t, 0.58f * t, 0.60f * t);
            b.flatQuad(c + Vec3(-s, 0, -s), c + Vec3(-s, 0, s), c + Vec3(0, s, 0), c + Vec3(0, s, 0), col);
            b.flatTri(c + Vec3(-s, 0, s), c + Vec3(s, 0, s), c + Vec3(0, s, 0), col * 1.05f);
            b.flatTri(c + Vec3(s, 0, s), c + Vec3(s, 0, -s), c + Vec3(0, s, 0), col * 0.9f);
            b.flatTri(c + Vec3(s, 0, -s), c + Vec3(-s, 0, -s), c + Vec3(0, s, 0), col * 0.95f);
        }
        for (int k = 0; k < 6; ++k) {
            float a = rng.range(0, 6.28f), r = rng.range(0.0f, 0.4f);
            blade(b, rng, Vec3(std::cos(a) * r, 0, std::sin(a) * r), rng.range(0.25f, 0.45f), 0.05f, rng.range(0, 6.28f), C(0.4f, 0.6f, 0.3f), C(0.9f, 1.1f, 0.5f));
        }
    }
    return b.data;
}

MeshData tropicalPlant(int variant) {
    Builder b;
    Rng rng(8400u + uint32_t(variant) * 43u);
    const int leaves = variant == 0 ? 7 : 6;
    for (int i = 0; i < leaves; ++i) {
        float a = float(i) * 2.0f * kPi / float(leaves) + rng.range(-0.2f, 0.2f);
        Vec3 hd(std::cos(a), 0, std::sin(a));
        float len = rng.range(1.5f, 2.1f);
        float lift = variant == 0 ? 0.9f : 1.6f;
        Vec3 base(hd.x * 0.1f, 0, hd.z * 0.1f);
        std::vector<Vec3> stem = {base, base + hd * 0.25f + Vec3(0, lift * 0.55f, 0), base + hd * 0.5f + Vec3(0, lift, 0)};
        b.tube(stem, {0.035f, 0.03f, 0.025f}, 4, C(0.35f, 0.6f, 0.25f), C(0.4f, 0.65f, 0.28f), false);
        Vec3 tip = stem.back();
        Vec3 dir = normalize(hd * 1.0f + Vec3(0, variant == 0 ? 0.1f : 0.5f, 0));
        Vec3 side = normalize(cross(dir, Vec3(0, 1, 0)));
        b.leaf(tip, dir, side, len, len * 0.5f, normalize(Vec3(0, 1, 0) + hd * 0.2f), C(0.12f, 0.42f, 0.22f), C(0.50f, 0.82f, 0.30f), 0.3f, 1.0f);
    }
    return b.data;
}

MeshData reed(int variant) {
    Builder b;
    Rng rng(9500u + uint32_t(variant) * 47u);
    if (variant == 0) {  // juncos com espigas
        for (int i = 0; i < 9; ++i) {
            float a = rng.range(0, 6.28f), r = rng.range(0, 0.25f), h = rng.range(1.0f, 1.7f);
            Vec3 bs(std::cos(a) * r, 0, std::sin(a) * r);
            blade(b, rng, bs, h, 0.05f, rng.range(0, 6.28f), C(0.30f, 0.52f, 0.28f), C(0.70f, 0.90f, 0.45f));
            if (i % 3 == 0) {
                Vec3 t = bs + Vec3(0, h * 0.8f, 0);
                b.tube({t, t + Vec3(0, 0.13f, 0), t + Vec3(0, 0.26f, 0)}, {0.04f, 0.045f, 0.03f}, 5, C(0.45f, 0.28f, 0.16f), C(0.52f, 0.34f, 0.2f), false);
            }
        }
    } else {  // vitoria-regia: folha redonda sobre a agua + flor
        const int seg = 14;
        uint32_t c = b.vertex(Vec3(0, 0.03f, 0), Vec3(0, 1, 0), C(0.34f, 0.74f, 0.36f), 0.15f);
        for (int i = 0; i <= seg; ++i) {
            float th = 2.0f * kPi * float(i) / float(seg);
            if (i == seg - 1) th = 2.0f * kPi * float(i + 0.55f) / float(seg);  // pequeno corte em V
            b.vertex(Vec3(std::cos(th) * 0.55f, 0.03f, std::sin(th) * 0.55f), Vec3(0, 1, 0), C(0.20f, 0.56f, 0.30f), 0.15f);
        }
        for (int i = 0; i < seg - 1; ++i) b.tri(c, c + 2 + uint32_t(i), c + 1 + uint32_t(i));
        for (int p = 0; p < 6; ++p) {
            float pa = float(p) * 2.0f * kPi / 6.0f;
            b.leaf(Vec3(0.1f, 0.05f, 0.05f), normalize(Vec3(std::cos(pa), 0.9f, std::sin(pa))), Vec3(-std::sin(pa), 0, std::cos(pa)), 0.2f, 0.12f, Vec3(0, 1, 0),
                   C(1.0f, 0.78f, 0.88f), C(1.0f, 0.95f, 0.97f), 0.1f, 0.2f);
        }
    }
    return b.data;
}

}  // namespace models
}  // namespace br
