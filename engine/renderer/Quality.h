#pragma once

namespace br {

enum class Quality { Low = 0, Medium = 1, High = 2 };

// Parametros que mudam com a qualidade grafica. A meta e manter o visual anime em celulares de entrada (Low)
// e usar mais detalhe onde o aparelho aguenta (High). Valores precisam ser validados em aparelho real.
struct QualitySettings {
    float vegetationDensity;   // fracao das instancias de vegetacao pequena que sao desenhadas (0..1)
    float drawDistScale;       // multiplica as distancias de desenho dos objetos
    float grassDist;           // distancia maxima da grama
    float treeLodDist;         // distancia onde a arvore troca para a malha simples
    int skyDownscale;          // 1 = 4096 px, 2 = 2048 px, 4 = 1024 px
    int waterRingCells;        // celulas por anel da malha do mar (mais = ondas mais suaves perto)
    bool waterReflection;      // reflexo do ceu na agua
    bool waterDetail;          // linhas de onda e brilhos extras na agua
    float fogEnd;              // fim da neblina (m)
    float farZ;
    int leafParticles;         // folhas caindo ao mesmo tempo
};

inline QualitySettings qualityPreset(Quality q) {
    switch (q) {
        case Quality::Low:    return {0.45f, 0.65f, 38.0f, 55.0f, 4, 24, false, false, 340.0f, 520.0f, 30};
        case Quality::High:   return {1.00f, 1.15f, 95.0f, 130.0f, 1, 48, true, true, 620.0f, 900.0f, 150};
        default:              return {0.75f, 0.90f, 65.0f, 90.0f, 2, 36, true, true, 480.0f, 720.0f, 70};
    }
}

}  // namespace br
