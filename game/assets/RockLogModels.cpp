#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include "assets/ModelParts.h"

namespace br {
namespace models {

namespace {

struct Ico { std::vector<Vec3> v; std::vector<std::array<int, 3>> f; };

Ico makeIco() {
    const float t = (1.0f + std::sqrt(5.0f)) * 0.5f;
    Ico m;
    m.v = {normalize(Vec3(-1, t, 0)), normalize(Vec3(1, t, 0)), normalize(Vec3(-1, -t, 0)), normalize(Vec3(1, -t, 0)),
           normalize(Vec3(0, -1, t)), normalize(Vec3(0, 1, t)), normalize(Vec3(0, -1, -t)), normalize(Vec3(0, 1, -t)),
           normalize(Vec3(t, 0, -1)), normalize(Vec3(t, 0, 1)), normalize(Vec3(-t, 0, -1)), normalize(Vec3(-t, 0, 1))};
    m.f = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
           {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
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
    return m;
}

struct RockStyle { Vec3 base; bool moss; float mossAmt; };

void addRockBlob(Builder& b, Rng& rng, const Vec3& center, float radius, const Vec3& scale, const RockStyle& st,
                 std::vector<ColliderCircle>* cols) {
    Ico ico = makeIco();
    std::vector<Vec3> pos(ico.v.size());
    for (size_t i = 0; i < ico.v.size(); ++i) {
        float r = 1.0f + (rng.uniform() - 0.5f) * 0.26f;  // irregularidade moderada: a malha e o colisor concordam
        pos[i] = center + Vec3(ico.v[i].x * scale.x, ico.v[i].y * scale.y, ico.v[i].z * scale.z) * (radius * r);
    }
    float maxR = 0.0f, top = -1e9f;
    for (const Vec3& p : pos) {
        maxR = std::max(maxR, std::hypot(p.x - center.x, p.z - center.z));
        top = std::max(top, p.y);
    }
    if (cols) cols->push_back({center.x, center.z, maxR, top});
    for (const auto& f : ico.f) {
        Vec3 a = pos[f[0]], bb = pos[f[1]], c = pos[f[2]];
        Vec3 cen = (a + bb + c) * (1.0f / 3.0f);
        Vec3 n = normalize(cross(bb - a, c - a));
        if (dot(n, cen - center) < 0) { std::swap(bb, c); n = n * -1.0f; }
        float tone = 0.88f + 0.22f * rng.uniform();
        Vec3 col = st.base * tone;
        col = col * (0.80f + 0.30f * clampf(n.y * 0.5f + 0.5f, 0, 1));
        if (st.moss) col = lerp(col, C(0.36f, 0.68f, 0.26f), smoothstepf(0.50f - st.mossAmt, 0.78f - st.mossAmt, n.y) * 0.92f);
        float low = (cen.y - center.y) / (radius * scale.y);
        col = col * (0.82f + 0.18f * smoothstepf(-0.9f, 0.2f, low));
        b.flatTri(a, bb, c, col);
    }
}

}  // namespace

MeshData rock(int variant, std::vector<ColliderCircle>* cols) {
    Builder b;
    Rng rng(4242u + uint32_t(variant) * 57u);
    const Vec3 gray = C(0.64f, 0.62f, 0.70f), warm = C(0.70f, 0.64f, 0.60f), wet = C(0.42f, 0.48f, 0.56f);
    switch (variant) {
        case 0: addRockBlob(b, rng, Vec3(0, 0.25f, 0), 1.0f, Vec3(1.0f, 0.8f, 0.95f), {gray, true, 0.0f}, cols); break;
        case 1: addRockBlob(b, rng, Vec3(0, 0.18f, 0), 1.0f, Vec3(1.45f, 0.5f, 1.0f), {warm, true, 0.1f}, cols); break;
        case 2: addRockBlob(b, rng, Vec3(0, 0.5f, 0), 0.9f, Vec3(0.75f, 1.25f, 0.8f), {gray, false, 0.0f}, cols); break;
        case 3:
            addRockBlob(b, rng, Vec3(0, 0.25f, 0), 0.9f, Vec3(1.0f, 0.8f, 1.0f), {gray, true, 0.0f}, cols);
            addRockBlob(b, rng, Vec3(1.15f, 0.12f, 0.45f), 0.55f, Vec3(1.0f, 0.8f, 0.9f), {warm, false, 0.0f}, cols);
            addRockBlob(b, rng, Vec3(-0.95f, 0.1f, 0.8f), 0.45f, Vec3(1.0f, 0.7f, 1.0f), {gray, true, 0.1f}, cols);
            break;
        case 4: addRockBlob(b, rng, Vec3(0, 0.1f, 0), 0.42f, Vec3(1.2f, 0.6f, 1.0f), {warm, false, 0.0f}, cols); break;
        case 5: addRockBlob(b, rng, Vec3(0, 0.9f, 0), 1.8f, Vec3(1.0f, 0.95f, 1.05f), {gray, true, 0.05f}, cols); break;
        case 6: addRockBlob(b, rng, Vec3(0, 0.05f, 0), 1.0f, Vec3(1.1f, 0.7f, 1.0f), {gray, true, 0.1f}, cols); break;
        default:
            addRockBlob(b, rng, Vec3(0, 0.2f, 0), 0.8f, Vec3(1.1f, 0.65f, 1.0f), {wet, false, 0.0f}, cols);
            addRockBlob(b, rng, Vec3(0.95f, 0.1f, -0.3f), 0.5f, Vec3(1.0f, 0.7f, 1.0f), {wet * 1.1f, false, 0.0f}, cols);
            break;
    }
    return b.data;
}

MeshData fallenLog(int variant, float* halfLenOut, float* radiusOut) {
    Builder b;
    Rng rng(6100u + uint32_t(variant) * 53u);
    const float L[4] = {1.9f, 1.5f, 2.1f, 1.6f}, R[4] = {0.32f, 0.36f, 0.34f, 0.30f};
    const float len = L[variant], r = R[variant];
    if (halfLenOut) *halfLenOut = len;
    if (radiusOut) *radiusOut = r;
    const float y = variant == 3 ? r * 0.55f : r;
    const Vec3 bark = C(0.42f, 0.30f, 0.22f), barkLight = C(0.58f, 0.43f, 0.31f);
    const Vec3 woodEnd = C(0.90f, 0.78f, 0.56f);
    std::vector<Vec3> pts;
    std::vector<float> radii;
    const int n = 6;
    for (int i = 0; i < n; ++i) {
        float t = float(i) / float(n - 1);
        pts.push_back(Vec3(-len + 2.0f * len * t, y + std::sin(t * 3.0f) * 0.03f, std::sin(t * 4.0f + float(variant)) * 0.04f));
        radii.push_back(r * (1.0f - 0.12f * t) * (1.0f + 0.05f * std::sin(t * 9.0f)));
    }
    b.tube(pts, radii, 8, bark, barkLight, false);
    // extremidade +x: corte limpo (anel de madeira clara)
    {
        Vec3 c = pts.back() + Vec3(0.005f, 0, 0);
        uint32_t ctr = b.vertex(c, Vec3(1, 0, 0), woodEnd * 1.05f, 0.0f);
        uint32_t ring[8];
        for (int j = 0; j < 8; ++j) {
            float a = 2.0f * kPi * float(j) / 8.0f;
            ring[j] = b.vertex(c + Vec3(0, std::cos(a) * radii.back() * 0.97f, std::sin(a) * radii.back() * 0.97f), Vec3(1, 0, 0), woodEnd, 0.0f);
        }
        for (int j = 0; j < 8; ++j) b.tri(ctr, ring[j], ring[(j + 1) % 8]);
    }
    // extremidade -x: quebrada (espetos irregulares) nas toras 1 e 3; cortada nas demais
    {
        Vec3 c = pts.front();
        bool broken = variant == 1 || variant == 3;
        uint32_t ring[8];
        for (int j = 0; j < 8; ++j) {
            float a = 2.0f * kPi * float(j) / 8.0f;
            ring[j] = b.vertex(c + Vec3(0, std::cos(a) * radii.front(), std::sin(a) * radii.front()), Vec3(-1, 0, 0), woodEnd * 0.95f, 0.0f);
        }
        for (int j = 0; j < 8; ++j) {
            int k = (j + 1) % 8;
            if (broken) {
                float h0 = rng.range(0.12f, 0.5f);
                Vec3 pj = c + Vec3(0, std::cos((float(j) + 0.5f) * 2.0f * kPi / 8.0f) * radii.front() * 0.35f, std::sin((float(j) + 0.5f) * 2.0f * kPi / 8.0f) * radii.front() * 0.35f) + Vec3(-h0, 0, 0);
                uint32_t sp = b.vertex(pj, Vec3(-1, 0.2f, 0), woodEnd * rng.range(0.75f, 1.0f), 0.0f);
                b.tri(ring[j], sp, ring[k]);
            } else {
                uint32_t ctr = b.vertex(c + Vec3(-0.005f, 0, 0), Vec3(-1, 0, 0), woodEnd, 0.0f);
                b.tri(ctr, ring[k], ring[j]);
            }
        }
    }
    // toco de galho
    if (variant == 1 || variant == 2) {
        Vec3 p = pts[2] + Vec3(0, r * 0.7f, r * 0.2f);
        b.tube({p, p + Vec3(0.1f, 0.25f, 0.05f), p + Vec3(0.2f, 0.45f, 0.1f)}, {0.07f, 0.055f, 0.04f}, 5, bark, barkLight, false);
    }
    // musgo nas toras 2 e 3
    if (variant >= 2) {
        for (int k = 0; k < 6; ++k) {
            float t = rng.range(0.1f, 0.9f);
            Vec3 c = pts[0] + (pts.back() - pts[0]) * t + Vec3(0, r * 0.92f, rng.range(-0.1f, 0.1f));
            float s = rng.range(0.18f, 0.34f);
            Vec3 col = C(0.34f, 0.68f, 0.26f) * rng.range(0.9f, 1.1f);
            b.flatTri(c + Vec3(-s, 0, -s * 0.6f), c + Vec3(-s * 0.4f, 0.09f, s * 0.6f), c + Vec3(s, 0, -s * 0.3f), col);
            b.flatTri(c + Vec3(-s * 0.4f, 0.09f, s * 0.6f), c + Vec3(s, 0, s * 0.5f), c + Vec3(s, 0, -s * 0.3f), col * 1.1f);
        }
    }
    return b.data;
}

}  // namespace models
}  // namespace br
