#pragma once
#include "math/Math.h"
#include "math/Noise.h"

namespace br {

inline constexpr float kWorldSize = 1280.0f;  // lado do mapa em metros (centrado em 0,0)

// Forma natural da ilha (sem lagos, rios nem plataformas de construcao).
// Funcao pura e deterministica: so depende de x e z.
inline float baseHeight(float x, float z) {
    constexpr float R = kWorldSize * 0.36f;  // raio medio da ilha
    constexpr float k = R / 230.0f;          // mantem larguras de praia/colina em metros reais
    float d = std::sqrt(x * x + z * z) / R;
    float n0 = fbm(x * 0.0030f - 40.0f, z * 0.0030f + 20.0f, 2, 7);
    float n1 = fbm(x * 0.008f + 10.0f, z * 0.008f - 5.0f, 3, 11);
    float shape = d + (n1 - 0.5f) * 0.50f + (n0 - 0.5f) * 0.45f;
    float s = (1.0f - shape) * k;  // positivo = terra firme
    if (s < 0.0f) return -7.0f * smoothstepf(0.0f, 0.5f, -s);
    float base = 3.5f * smoothstepf(0.0f, 0.5f, s);
    float hills = std::max(0.0f, fbm(x * 0.012f + 3.0f, z * 0.012f + 7.0f, 4, 23) - 0.47f) * 34.0f * smoothstepf(0.15f, 0.5f, s);
    float mount = std::max(0.0f, fbm(x * 0.0042f + 90.0f, z * 0.0042f - 33.0f, 3, 91) - 0.56f) * 110.0f * smoothstepf(0.35f, 0.9f, s);
    float detail = (fbm(x * 0.05f, z * 0.05f, 3, 31) - 0.5f) * 1.6f * smoothstepf(0.05f, 0.2f, s);
    return base + hills + mount + detail;
}

}  // namespace br
