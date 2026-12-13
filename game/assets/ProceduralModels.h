#pragma once
#include <vector>
#include "assets/ModelParts.h"
#include "renderer/MeshData.h"
#include "world/World.h"

namespace br {
namespace models {

// Todos os modelos sao gerados por codigo (sem arquivos externos), com cores nos vertices.
MeshData playerCapsule();
MeshData shadowDisc();

// lod 0 = completo; lod 1 = simplificado (so arvores, palmeiras e arbustos mudam)
MeshData buildModel(int category, int variant, int lod = 0);

// informacoes de colisao derivadas da propria malha (colisor e malha nunca se desencontram)
const std::vector<ColliderCircle>& rockColliders(int variant);
float treeTrunkRadius(int variant);
struct LogDims { float halfLen, radius; };
LogDims logDims(int variant);

}  // namespace models
}  // namespace br
