#pragma once
#include <cstdint>
#include "world/World.h"

namespace br {

// Distribuicao da vegetacao pelo mapa. Considera tipo de terreno, altura, inclinacao, regiao (floresta, campo,
// costa, encosta), proximidade da agua, de construcoes e de trilhas, e a densidade configurada em VegetationConfig.
void scatterVegetation(World& world, uint32_t seed);

// Area de demonstracao: uma vitrine ao lado do lago inicial, com um exemplar de cada elemento (arvores grandes e pequenas,
// arbustos, flores, pedras, rochas com musgo, troncos, samambaias, areia, plantas aquaticas...).
void placeDemoArea(World& world, const Vec3& center, float lakeX, float lakeZ, uint32_t seed);

}  // namespace br
