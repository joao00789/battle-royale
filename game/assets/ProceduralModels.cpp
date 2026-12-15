#include "assets/ProceduralModels.h"
#include <cmath>
#include "assets/BrmModels.h"

namespace br {
namespace models {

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
            uint32_t a = uint32_t(i * seg + j), bb = uint32_t(i * seg + (j + 1) % seg);
            uint32_t c = uint32_t((i + 1) * seg + j), d = uint32_t((i + 1) * seg + (j + 1) % seg);
            b.tri(a, bb, c); b.tri(bb, d, c);
        }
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
    for (int i = 0; i < seg; ++i) b.tri(c, c + 2 + uint32_t(i), c + 1 + uint32_t(i));
    return b.data;
}

MeshData buildModel(int category, int variant, int lod) {
    switch (category) {
        case kTree: { MeshData m; if (loadGlbTree(variant, lod, m)) return m; return broadleafTree(variant % 7, lod > 0 ? 1 : 0); }
        case kPalm: return palmTree(variant, lod);
        case kRock: return rock(variant);
        case kBush: return bush(variant, lod);
        case kHouse: return house(variant);
        case kGrass: return grassTuft(variant);
        case kFlower: return flower(variant);
        case kFern: return fern(variant);
        case kMushroom: return mushroom(variant);
        case kLog: return fallenLog(variant);
        case kTallGrass: return tallGrass(variant);
        case kGroundCover: return groundCover(variant);
        case kTropical: return tropicalPlant(variant);
        default: return reed(variant);
    }
}

const std::vector<ColliderCircle>& rockColliders(int variant) {
    static std::vector<ColliderCircle> cache[kMaxVariants];
    static bool done[kMaxVariants] = {};
    int v = variant % kMaxVariants;
    if (!done[v]) { rock(v, &cache[v]); done[v] = true; }
    return cache[v];
}

float treeTrunkRadius(int variant) {
    static const float r[kGlbTreeCount] = {0.62f, 0.40f, 0.72f, 0.66f};  // redonda, pinheiro, rosa, salgueiro
    return r[variant % kGlbTreeCount] * 1.05f;
}

LogDims logDims(int variant) {
    LogDims d{};
    fallenLog(variant, &d.halfLen, &d.radius);
    return d;
}

}  // namespace models
}  // namespace br
