#pragma once
#include <vector>
#include "renderer/MeshData.h"

namespace br {
namespace models {

// Arvores feitas pelo usuario (GLB), convertidas por tools/asset_pipeline/convert_trees.py para models/tree_*.brm.
// 0 = redonda, 1 = pinheiro, 2 = rosa (cerejeira), 3 = salgueiro. lod: 0 completo, 1 medio, 2 distante.
constexpr int kGlbTreeCount = 4;
// Devolve false se o arquivo nao existe (o chamador usa a arvore procedural como reserva).
bool loadGlbTree(int variant, int lod, MeshData& out);

// Aviao do jogo (models/plane.brm): parte 0 = corpo, partes 1..4 = helices (posicao original do modelo; o pivo e o centro da caixa).
bool loadPlaneParts(std::vector<MeshData>& parts);

}  // namespace models
}  // namespace br
