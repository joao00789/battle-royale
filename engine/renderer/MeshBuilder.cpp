#include "renderer/MeshBuilder.h"
#include <algorithm>
#include <cmath>

namespace br {

uint32_t Builder::vertex(const Vec3& p, const Vec3& n, const Vec3& c, float sway) {
    Vertex v{p.x, p.y, p.z, n.x, n.y, n.z, c.x, c.y, c.z, sway};
    data.vertices.push_back(v);
    return static_cast<uint32_t>(data.vertices.size() - 1);
}

void Builder::tri(uint32_t a, uint32_t b, uint32_t c) {
    data.indices.push_back(a);
    data.indices.push_back(b);
    data.indices.push_back(c);
}

void Builder::flatTri(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& col, float sway) {
    Vec3 n = normalize(cross(b - a, c - a));
    uint32_t i0 = vertex(a, n, col, sway), i1 = vertex(b, n, col, sway), i2 = vertex(c, n, col, sway);
    tri(i0, i1, i2);
}

void Builder::flatQuad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& col, float sway) {
    Vec3 n = normalize(cross(b - a, c - a));
    uint32_t i0 = vertex(a, n, col, sway), i1 = vertex(b, n, col, sway);
    uint32_t i2 = vertex(c, n, col, sway), i3 = vertex(d, n, col, sway);
    tri(i0, i1, i2);
    tri(i0, i2, i3);
}

void Builder::box(const Vec3& mn, const Vec3& mx, const Vec3& side, const Vec3& top) {
    const float x0 = mn.x, y0 = mn.y, z0 = mn.z, x1 = mx.x, y1 = mx.y, z1 = mx.z;
    flatQuad({x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {x1, y0, z1}, side);
    flatQuad({x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, {x0, y0, z0}, side * 0.92f);
    flatQuad({x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, {x0, y0, z1}, side * 0.96f);
    flatQuad({x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, {x1, y0, z0}, side * 0.88f);
    flatQuad({x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, top);
    flatQuad({x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, side * 0.6f);
}

void Builder::tube(const std::vector<Vec3>& pts, const std::vector<float>& radii, int seg,
                   const Vec3& c0, const Vec3& c1, bool bands) {
    const int n = static_cast<int>(pts.size());
    if (n < 2 || static_cast<int>(radii.size()) < n || seg < 3) return;
    Vec3 t0 = normalize(pts[1] - pts[0]);
    Vec3 ref = std::fabs(t0.y) > 0.9f ? Vec3(1, 0, 0) : Vec3(0, 1, 0);
    const uint32_t base = static_cast<uint32_t>(data.vertices.size());
    for (int i = 0; i < n; ++i) {
        Vec3 t = normalize(pts[std::min(i + 1, n - 1)] - pts[std::max(i - 1, 0)]);
        Vec3 u = cross(t, ref);
        if (length(u) < 1e-4f) u = Vec3(1, 0, 0);
        u = normalize(u);
        Vec3 v = cross(t, u);
        float k = static_cast<float>(i) / static_cast<float>(n - 1);
        Vec3 col = lerp(c0, c1, k);
        if (bands && (i % 2) == 1) col = col * 0.86f;
        for (int j = 0; j < seg; ++j) {
            float a = 2.0f * kPi * static_cast<float>(j) / static_cast<float>(seg);
            Vec3 dir = u * std::cos(a) + v * std::sin(a);
            vertex(pts[i] + dir * radii[i], dir, col, 0.0f);
        }
    }
    for (int i = 0; i < n - 1; ++i) {
        for (int j = 0; j < seg; ++j) {
            uint32_t a = base + i * seg + j, b = base + i * seg + (j + 1) % seg;
            uint32_t c = base + (i + 1) * seg + j, d = base + (i + 1) * seg + (j + 1) % seg;
            tri(a, b, c);
            tri(b, d, c);
        }
    }
}

void Builder::leaf(const Vec3& base, const Vec3& dir, const Vec3& side, float len, float width, const Vec3& normal,
                   const Vec3& cb, const Vec3& ct, float swB, float swT) {
    Vec3 mid = base + dir * (len * 0.42f);
    uint32_t a = vertex(base, normal, cb, swB);
    uint32_t l = vertex(mid - side * (width * 0.5f), normal, lerp(cb, ct, 0.45f), (swB + swT) * 0.5f);
    uint32_t tip = vertex(base + dir * len, normal, ct, swT);
    uint32_t r = vertex(mid + side * (width * 0.5f), normal, lerp(cb, ct, 0.45f), (swB + swT) * 0.5f);
    tri(a, l, tip);
    tri(a, tip, r);
}

}  // namespace br
