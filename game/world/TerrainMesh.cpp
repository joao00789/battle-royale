#include "world/TerrainMesh.h"
#include <algorithm>
#include <cmath>

namespace br {

std::vector<TerrainChunkData> buildTerrainChunks(const World& world) {
    const int kChunks = int(World::kSize / 80.0f), kCells = 32;  // blocos de 80 m, celulas de 2,5 m
    const float cellSize = World::kSize / float(kChunks * kCells);
    const float half = World::kSize * 0.5f;
    const float e = 0.7f;
    std::vector<TerrainChunkData> out;
    out.reserve(kChunks * kChunks);

    for (int cj = 0; cj < kChunks; ++cj) {
        for (int ci = 0; ci < kChunks; ++ci) {
            TerrainChunkData chunk;
            const int row = kCells + 1;
            chunk.mesh.vertices.reserve(row * row);
            float minY = 1e9f, maxY = -1e9f;
            for (int j = 0; j <= kCells; ++j) {
                for (int i = 0; i <= kCells; ++i) {
                    float x = -half + float(ci * kCells + i) * cellSize;
                    float z = -half + float(cj * kCells + j) * cellSize;
                    float h = World::height(x, z);
                    float dhdx = (World::height(x + e, z) - World::height(x - e, z)) / (2 * e);
                    float dhdz = (World::height(x, z + e) - World::height(x, z - e)) / (2 * e);
                    Vec3 n = normalize(Vec3(-dhdx, 1.0f, -dhdz));
                    Vec3 c = world.terrainColor(x, z, h, std::sqrt(dhdx * dhdx + dhdz * dhdz));
                    chunk.mesh.vertices.push_back({x, h, z, n.x, n.y, n.z, c.x, c.y, c.z, 0.0f});
                    minY = std::min(minY, h);
                    maxY = std::max(maxY, h);
                }
            }
            for (int j = 0; j < kCells; ++j) {
                for (int i = 0; i < kCells; ++i) {
                    uint32_t a = j * row + i, b = (j + 1) * row + i, c = j * row + i + 1, d = (j + 1) * row + i + 1;
                    chunk.mesh.indices.insert(chunk.mesh.indices.end(), {a, b, c, c, b, d});
                }
            }
            float size = float(kCells) * cellSize;
            chunk.center = Vec3(-half + (float(ci) + 0.5f) * size, (minY + maxY) * 0.5f, -half + (float(cj) + 0.5f) * size);
            float hy = (maxY - minY) * 0.5f;
            chunk.radius = std::sqrt(2.0f * (size * 0.5f) * (size * 0.5f) + hy * hy) + 1.0f;
            out.push_back(std::move(chunk));
        }
    }
    return out;
}

// Agua: na costa (e onde o fundo e raso) usa EXATAMENTE a mesma grade e a mesma triangulacao do terreno (celulas de 2,5 m),
// entao a profundidade interpolada coincide com a superficie do terreno e a linha da costa fica exata (sem manchas na areia).
// Longe da costa usa quadrados grandes; em volta do mapa ha um anel enorme de mar profundo (o horizonte some na nevoa).
WaterData buildWater() {
    const float cell = 2.5f, half = World::kSize * 0.5f;
    const int tileCells = 8;                       // 8 celulas = 20 m por bloco
    const float tile = cell * float(tileCells);
    const int tiles = int(World::kSize / tile);
    const float kDeep = 7.0f;                      // a partir daqui a cor ja nao muda
    WaterData w;
    auto addVert = [&](float x, float z, float depth) {
        // inclinacao do fundo: o shader converte "profundidade" em "metros ate a costa" (espuma de largura constante)
        const float e = 1.0f;
        float dhdx = (World::height(x + e, z) - World::height(x - e, z)) / (2 * e);
        float dhdz = (World::height(x, z + e) - World::height(x, z - e)) / (2 * e);
        w.vertices.push_back(x); w.vertices.push_back(0.0f); w.vertices.push_back(z); w.vertices.push_back(depth);
        w.vertices.push_back(std::sqrt(dhdx * dhdx + dhdz * dhdz));
        return uint32_t(w.vertices.size() / 5 - 1);
    };
    for (int tj = 0; tj < tiles; ++tj) {
        for (int ti = 0; ti < tiles; ++ti) {
            const float x0 = -half + float(ti) * tile, z0 = -half + float(tj) * tile;
            float minH = 1e9f, maxH = -1e9f;
            for (int j = 0; j <= tileCells; ++j)
                for (int i = 0; i <= tileCells; ++i) {
                    float h = World::height(x0 + float(i) * cell, z0 + float(j) * cell);
                    minH = std::min(minH, h); maxH = std::max(maxH, h);
                }
            if (minH > 0.5f) continue;  // bloco todo em terra firme
            if (-maxH >= kDeep) {       // so mar fundo: um unico quadrado
                uint32_t a = addVert(x0, z0, -World::height(x0, z0)), b = addVert(x0, z0 + tile, -World::height(x0, z0 + tile));
                uint32_t c = addVert(x0 + tile, z0, -World::height(x0 + tile, z0)), d = addVert(x0 + tile, z0 + tile, -World::height(x0 + tile, z0 + tile));
                w.indices.insert(w.indices.end(), {a, b, c, c, b, d});
                continue;
            }
            const uint32_t base = uint32_t(w.vertices.size() / 5), row = uint32_t(tileCells + 1);
            for (int j = 0; j <= tileCells; ++j)
                for (int i = 0; i <= tileCells; ++i) {
                    float x = x0 + float(i) * cell, z = z0 + float(j) * cell;
                    addVert(x, z, -World::height(x, z));
                }
            for (int j = 0; j < tileCells; ++j)
                for (int i = 0; i < tileCells; ++i) {
                    uint32_t a = base + j * row + i, b = base + (j + 1) * row + i, c = base + j * row + i + 1, d = base + (j + 1) * row + i + 1;
                    w.indices.insert(w.indices.end(), {a, b, c, c, b, d});
                }
        }
    }
    // anel externo (mar profundo ate bem longe)
    const float far = 6000.0f, deep = 12.0f;
    const float xs[4] = {-far, -half, half, far};
    for (int j = 0; j < 3; ++j)
        for (int i = 0; i < 3; ++i) {
            if (i == 1 && j == 1) continue;
            uint32_t a = addVert(xs[i], xs[j], deep), b = addVert(xs[i], xs[j + 1], deep);
            uint32_t c = addVert(xs[i + 1], xs[j], deep), d = addVert(xs[i + 1], xs[j + 1], deep);
            w.indices.insert(w.indices.end(), {a, b, c, c, b, d});
        }
    return w;
}

}  // namespace br
