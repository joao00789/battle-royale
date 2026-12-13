#pragma once
#include <vector>

namespace br {

// Zona circular que altera a densidade de cada tipo de vegetacao (0 = nenhuma, 1 = normal, 2 = o dobro).
struct DensityZone {
    float x, z, radius;
    float trees = 1.0f, shrubs = 1.0f, grass = 1.0f, flowers = 1.0f, rocks = 1.0f, logs = 1.0f, ferns = 1.0f;
};

// Controle de densidade global e por regiao. Altere aqui para ajustar a vegetacao do mapa sem mexer no codigo de distribuicao.
struct VegetationConfig {
    float trees = 1.0f, shrubs = 1.0f, grass = 1.0f, flowers = 1.0f, rocks = 1.0f, logs = 1.0f, ferns = 1.0f;
    std::vector<DensityZone> zones;

    // multiplicador total em (x,z) para o tipo escolhido (membro de ponteiro)
    float at(float VegetationConfig::*global, float DensityZone::*zoneMember, float x, float z) const {
        float m = this->*global;
        for (const DensityZone& zn : zones) {
            float dx = x - zn.x, dz = z - zn.z, d2 = dx * dx + dz * dz;
            if (d2 < zn.radius * zn.radius) {
                float t = 1.0f - d2 / (zn.radius * zn.radius);  // 1 no centro, 0 na borda
                m *= 1.0f + (zn.*zoneMember - 1.0f) * (t > 0.25f ? 1.0f : t * 4.0f);
            }
        }
        return m;
    }
};

}  // namespace br
