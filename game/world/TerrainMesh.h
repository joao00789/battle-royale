#pragma once
#include <vector>
#include "math/Math.h"
#include "renderer/MeshData.h"
#include "world/World.h"

namespace br {

struct TerrainChunkData {
    MeshData mesh;
    Vec3 center;
    float radius;
};

constexpr int kTerrainChunks = int(World::kSize / 80.0f);  // blocos por lado

// Um bloco (ci, cj) do terreno; usado para refazer so a area editada no painel debug
TerrainChunkData buildTerrainChunk(const World& world, int ci, int cj);

// Terreno dividido em blocos de 80 m (para descartar os que estao fora da tela)
std::vector<TerrainChunkData> buildTerrainChunks(const World& world);

// Malha do mar: x, y, z, profundidade (negativa em terra), inclinacao do fundo
struct WaterData {
    std::vector<float> vertices;  // 5 floats por vertice
    std::vector<uint32_t> indices;
};
WaterData buildWater();

}  // namespace br
