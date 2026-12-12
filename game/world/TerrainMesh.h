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

// Terreno dividido em blocos de 80 m (para descartar os que estao fora da tela)
std::vector<TerrainChunkData> buildTerrainChunks(const World& world);

// Malha do mar: x, y, z, profundidade (negativa em terra), inclinacao do fundo
struct WaterData {
    std::vector<float> vertices;  // 5 floats por vertice
    std::vector<uint32_t> indices;
};
WaterData buildWater();

}  // namespace br
