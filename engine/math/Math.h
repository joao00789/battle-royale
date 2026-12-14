#pragma once
#include <cmath>

namespace br {

constexpr float kPi = 3.14159265358979f;

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float smoothstepf(float e0, float e1, float x) {
    float t = clampf((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
inline float wrapAngle(float a) {
    while (a > kPi) a -= 2.0f * kPi;
    while (a < -kPi) a += 2.0f * kPi;
    return a;
}

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator*(const Vec3& o) const { return {x * o.x, y * o.y, z * o.z}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
};

inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(const Vec3& v) { return std::sqrt(dot(v, v)); }
inline Vec3 normalize(const Vec3& v) {
    float l = length(v);
    return l > 1e-8f ? v * (1.0f / l) : Vec3(0, 1, 0);
}
inline Vec3 lerp(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }
inline Vec3 mul(const Vec3& a, const Vec3& b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }

// Matriz 4x4 em ordem de colunas (formato do OpenGL): m[coluna*4 + linha]
struct Mat4 {
    float m[16];

    static Mat4 zero() { Mat4 r; for (float& v : r.m) v = 0; return r; }
    static Mat4 identity() { Mat4 r = zero(); r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1; return r; }

    static Mat4 perspective(float fovY, float aspect, float nearZ, float farZ) {
        Mat4 r = zero();
        float f = 1.0f / std::tan(fovY * 0.5f);
        r.m[0] = f / aspect;
        r.m[5] = f;
        r.m[10] = (farZ + nearZ) / (nearZ - farZ);
        r.m[11] = -1.0f;
        r.m[14] = (2.0f * farZ * nearZ) / (nearZ - farZ);
        return r;
    }

    static Mat4 lookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
        Vec3 f = normalize(center - eye);
        Vec3 s = normalize(cross(f, up));
        Vec3 u = cross(s, f);
        Mat4 r = identity();
        r.m[0] = s.x; r.m[4] = s.y; r.m[8]  = s.z;
        r.m[1] = u.x; r.m[5] = u.y; r.m[9]  = u.z;
        r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
        r.m[12] = -dot(s, eye);
        r.m[13] = -dot(u, eye);
        r.m[14] = dot(f, eye);
        return r;
    }

    static Mat4 translate(const Vec3& t) { Mat4 r = identity(); r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z; return r; }
    static Mat4 scale(float s) { Mat4 r = identity(); r.m[0] = r.m[5] = r.m[10] = s; return r; }
    static Mat4 rotateY(float a) {
        Mat4 r = identity();
        float c = std::cos(a), s = std::sin(a);
        r.m[0] = c; r.m[8] = s; r.m[2] = -s; r.m[10] = c;
        return r;
    }
    static Mat4 rotateX(float a) {
        Mat4 r = identity();
        float c = std::cos(a), s = std::sin(a);
        r.m[5] = c; r.m[9] = -s; r.m[6] = s; r.m[10] = c;
        return r;
    }
    // posicao * rotacao em Y * escala uniforme
    static Mat4 trs(const Vec3& p, float yaw, float s) {
        Mat4 r = rotateY(yaw);
        for (int i = 0; i < 3; ++i) { r.m[i] *= s; r.m[4 + i] *= s; r.m[8 + i] *= s; }
        r.m[12] = p.x; r.m[13] = p.y; r.m[14] = p.z;
        return r;
    }

    // posicao * (eixo Y alinhado a 'up', ex.: normal do terreno) * giro 'yaw' * escala por eixo
    static Mat4 trs(const Vec3& p, const Vec3& up, float yaw, const Vec3& sc) {
        Vec3 u = normalize(up);
        // Rodrigues: gira (0,1,0) para u
        Vec3 axis = cross(Vec3(0, 1, 0), u);
        float s = length(axis), c = u.y;
        float R[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        if (s > 1e-6f) {
            Vec3 k = axis * (1.0f / s);
            float t = 1.0f - c;
            R[0][0] = c + k.x * k.x * t;       R[0][1] = k.x * k.y * t - k.z * s; R[0][2] = k.x * k.z * t + k.y * s;
            R[1][0] = k.y * k.x * t + k.z * s; R[1][1] = c + k.y * k.y * t;       R[1][2] = k.y * k.z * t - k.x * s;
            R[2][0] = k.z * k.x * t - k.y * s; R[2][1] = k.z * k.y * t + k.x * s; R[2][2] = c + k.z * k.z * t;
        }
        float cy = std::cos(yaw), sy = std::sin(yaw);
        // colunas da rotacao em Y (x', y', z') = (cy,0,-sy), (0,1,0), (sy,0,cy)
        const float Y[3][3] = {{cy, 0, sy}, {0, 1, 0}, {-sy, 0, cy}};  // Y[linha][coluna]
        Mat4 r = identity();
        for (int col = 0; col < 3; ++col) {
            float scl = col == 0 ? sc.x : (col == 1 ? sc.y : sc.z);
            for (int row = 0; row < 3; ++row) {
                float v = 0;
                for (int k = 0; k < 3; ++k) v += R[row][k] * Y[k][col];
                r.m[col * 4 + row] = v * scl;
            }
        }
        r.m[12] = p.x; r.m[13] = p.y; r.m[14] = p.z;
        return r;
    }

    Mat4 operator*(const Mat4& b) const {
        Mat4 r;
        for (int c = 0; c < 4; ++c)
            for (int row = 0; row < 4; ++row) {
                float sum = 0;
                for (int k = 0; k < 4; ++k) sum += m[k * 4 + row] * b.m[c * 4 + k];
                r.m[c * 4 + row] = sum;
            }
        return r;
    }
};

// Frustum de visao (6 planos) para descartar objetos fora da tela
struct Frustum {
    float p[6][4];

    void set(const Mat4& vp) {
        const float* m = vp.m;
        float r[4][4];
        for (int i = 0; i < 4; ++i)
            for (int c = 0; c < 4; ++c) r[i][c] = m[c * 4 + i];
        for (int c = 0; c < 4; ++c) {
            p[0][c] = r[3][c] + r[0][c];
            p[1][c] = r[3][c] - r[0][c];
            p[2][c] = r[3][c] + r[1][c];
            p[3][c] = r[3][c] - r[1][c];
            p[4][c] = r[3][c] + r[2][c];
            p[5][c] = r[3][c] - r[2][c];
        }
        for (int i = 0; i < 6; ++i) {
            float l = std::sqrt(p[i][0] * p[i][0] + p[i][1] * p[i][1] + p[i][2] * p[i][2]);
            if (l > 1e-8f) for (int c = 0; c < 4; ++c) p[i][c] /= l;
        }
    }

    bool sphereVisible(const Vec3& c, float radius) const {
        for (int i = 0; i < 6; ++i)
            if (p[i][0] * c.x + p[i][1] * c.y + p[i][2] * c.z + p[i][3] < -radius) return false;
        return true;
    }
};

}  // namespace br
