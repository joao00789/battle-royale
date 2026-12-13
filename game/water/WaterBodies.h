#pragma once
#include <vector>
#include "math/Math.h"

namespace br {

enum class WaterKind { Ocean = 0, Lake = 1, Pond = 2, River = 3, Stream = 4 };

struct LakeDef {
    float x, z, radius, level, depth;
    WaterKind kind;
    float ph[3];  // fases do contorno irregular
};

struct RiverPoint { float x, z, level, halfWidth; };
struct RiverDef {
    WaterKind kind;
    std::vector<RiverPoint> pts;  // da nascente ate a foz; o nivel da agua so desce
};

// Corpos d'agua doce do mapa (lagos, lagoas, rios e riachos) e como eles esculpem o terreno.
// O oceano e o nivel y = 0 em todo o mapa. Tudo e deterministico: nao depende de semente.
class WaterBodies {
public:
    static const WaterBodies& get();

    // altura final do terreno depois de cavar leitos e levantar margens
    float carve(float x, float z, float baseH) const;
    // distancia (m) ate a borda da agua doce mais proxima (negativa = dentro). level = nivel dessa agua.
    float freshDistance(float x, float z, float* level = nullptr) const;
    const std::vector<LakeDef>& lakes() const { return lakes_; }
    const std::vector<RiverDef>& rivers() const { return rivers_; }

private:
    WaterBodies();
    void traceRiver(float sx, float sz, float startLevel, float halfWidth, WaterKind kind, float dirX, float dirZ);
    void buildGrid();

    std::vector<LakeDef> lakes_;
    std::vector<RiverDef> rivers_;
    struct SegRef { int river, seg; };
    std::vector<std::vector<SegRef>> grid_;
};

float lakeEdgeFactor(const LakeDef& l, float dx, float dz);  // contorno irregular: raio efetivo = radius * fator

}  // namespace br
