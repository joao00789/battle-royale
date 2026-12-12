#pragma once
#include "renderer/MeshData.h"

namespace br {
namespace models {

// Todos os modelos sao gerados por codigo (sem arquivos externos), com cores nos vertices.
MeshData broadleafTree(int variant);  // 0..3 (3 = cerejeira rosa)
MeshData palmTree(int variant);       // 0..1
MeshData rock(int variant);           // 0..3
MeshData bush(int variant);           // 0..1
MeshData house(int variant);          // 0..2
MeshData grassTuft(int variant);      // 0..1
MeshData flower(int variant);         // 0..2
MeshData playerCapsule();
MeshData shadowDisc();

MeshData buildModel(int category, int variant);

}  // namespace models
}  // namespace br
