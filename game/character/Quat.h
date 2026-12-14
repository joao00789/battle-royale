#pragma once
#include <cmath>
#include "math/Math.h"

namespace br {

// Quaternion minimo para as animacoes do personagem (sem dependencias de GL).
struct Quat {
    float w = 1, x = 0, y = 0, z = 0;
};
inline Quat qmul(const Quat& a, const Quat& b) {
    return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}
inline Quat qconj(const Quat& q) { return {q.w, -q.x, -q.y, -q.z}; }
inline Quat qnorm(const Quat& q) {
    float l = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    if (l < 1e-9f) return Quat{};
    return {q.w / l, q.x / l, q.y / l, q.z / l};
}
inline Quat qaxis(const Vec3& axis, float ang) {
    Vec3 a = normalize(axis);
    float s = std::sin(ang * 0.5f);
    return {std::cos(ang * 0.5f), a.x * s, a.y * s, a.z * s};
}
inline Vec3 qrot(const Quat& q, const Vec3& v) {
    Vec3 u(q.x, q.y, q.z);
    Vec3 t = cross(u, v) * 2.0f;
    return v + t * q.w + cross(u, t);
}
// menor rotacao que leva a direcao a em b
inline Quat qfromTo(const Vec3& a, const Vec3& b) {
    Vec3 u = normalize(a), v = normalize(b);
    float d = dot(u, v);
    if (d > 0.99999f) return Quat{};
    if (d < -0.99999f) {
        Vec3 ax = std::fabs(u.x) < 0.9f ? cross(u, Vec3(1, 0, 0)) : cross(u, Vec3(0, 1, 0));
        return qaxis(ax, kPi);
    }
    Vec3 c = cross(u, v);
    return qnorm({1.0f + d, c.x, c.y, c.z});
}
inline Quat qnlerp(const Quat& a, const Quat& b, float t) {
    float d = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
    float s = d < 0 ? -1.0f : 1.0f;
    return qnorm({a.w + (s * b.w - a.w) * t, a.x + (s * b.x - a.x) * t, a.y + (s * b.y - a.y) * t, a.z + (s * b.z - a.z) * t});
}
// matriz (colunas) rotacao q + translacao p
inline Mat4 qmat(const Quat& q, const Vec3& p) {
    Mat4 r = Mat4::identity();
    float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z, xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z, wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
    r.m[0] = 1 - 2 * (yy + zz); r.m[1] = 2 * (xy + wz);     r.m[2] = 2 * (xz - wy);
    r.m[4] = 2 * (xy - wz);     r.m[5] = 1 - 2 * (xx + zz); r.m[6] = 2 * (yz + wx);
    r.m[8] = 2 * (xz + wy);     r.m[9] = 2 * (yz - wx);     r.m[10] = 1 - 2 * (xx + yy);
    r.m[12] = p.x; r.m[13] = p.y; r.m[14] = p.z;
    return r;
}

}  // namespace br
