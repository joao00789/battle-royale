#pragma once
#include <vector>
#include "renderer/MeshData.h"

namespace br {
namespace models {

// Todos os modelos sao gerados por codigo (sem arquivos externos), com cores nos vertices.
MeshData broadleafTree(int variant, bool lod = false);  // 0..3 (3 = cerejeira rosa); lod = versao simples p/ longe (~250 triangulos)
MeshData palmTree(int variant);       // 0..1
MeshData rock(int variant);           // 0..3
MeshData bush(int variant);           // 0..1
MeshData house(int variant);          // 0..2
MeshData grassTuft(int variant);      // 0..1
MeshData flower(int variant);         // 0..2
MeshData fern(int variant);           // 0..1
MeshData mushroom(int variant);       // 0..1
MeshData fallenLog(int variant);      // 0..1
MeshData playerCapsule();
MeshData shadowDisc();

// Colisao no formato real de cada modelo (coordenadas do modelo, sem escala/rotacao). top = altura maxima.
struct LocalCircle { float x, z, r, top; };
std::vector<LocalCircle> rockColliders(int variant);
std::vector<LocalCircle> logColliders(int variant);

// Pontos de loot dentro das casas (coordenadas locais da casa).
struct LocalPoint { float x, z; };
std::vector<LocalPoint> houseLootSpots(int variant);

MeshData buildModel(int category, int variant, bool lod = false);

}  // namespace models
}  // namespace br
