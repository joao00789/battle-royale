#pragma once
#include <cmath>
#include <cstdint>
#include "math/Math.h"

namespace br {

inline uint32_t hashU32(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU;
    x ^= x >> 15; x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

inline float hash2(int ix, int iz, uint32_t seed) {
    uint32_t h = hashU32(uint32_t(ix) * 374761393U + uint32_t(iz) * 668265263U + seed * 2246822519U + 1013904223U);
    return float(h & 0xFFFFFFu) / 16777215.0f;
}

inline float valueNoise(float x, float z, uint32_t seed) {
    int x0 = int(std::floor(x)), z0 = int(std::floor(z));
    float fx = x - float(x0), fz = z - float(z0);
    float u = fx * fx * (3.0f - 2.0f * fx), v = fz * fz * (3.0f - 2.0f * fz);
    float a = hash2(x0, z0, seed), b = hash2(x0 + 1, z0, seed);
    float c = hash2(x0, z0 + 1, seed), d = hash2(x0 + 1, z0 + 1, seed);
    return lerpf(lerpf(a, b, u), lerpf(c, d, u), v);
}

// Ruido fractal, resultado aproximadamente em [0,1]
inline float fbm(float x, float z, int octaves, uint32_t seed) {
    float sum = 0, amp = 0.5f, total = 0;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * valueNoise(x, z, seed + uint32_t(i) * 131U);
        total += amp;
        x = x * 2.03f + 17.1f;
        z = z * 2.03f - 9.7f;
        amp *= 0.5f;
    }
    return sum / total;
}

class Rng {
public:
    explicit Rng(uint32_t seed = 1) : s_(hashU32(seed) | 1U) { for (int i = 0; i < 4; ++i) next(); }
    uint32_t next() { s_ ^= s_ << 13; s_ ^= s_ >> 17; s_ ^= s_ << 5; return s_; }
    float uniform() { return float(next() & 0xFFFFFFu) / 16777216.0f; }
    float range(float a, float b) { return a + (b - a) * uniform(); }
    int rangeInt(int a, int b) { return a + int(next() % uint32_t(b - a + 1)); }
    Vec3 unitSphere() {
        float z = range(-1.0f, 1.0f), phi = range(0.0f, 2.0f * kPi);
        float r = std::sqrt(std::fmax(0.0f, 1.0f - z * z));
        return Vec3(r * std::cos(phi), z, r * std::sin(phi));
    }
private:
    uint32_t s_;
};

}  // namespace br
