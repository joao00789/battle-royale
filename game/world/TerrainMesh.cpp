#include "world/TerrainMesh.h"
#include <algorithm>
#include <cmath>

namespace br {

std::vector<TerrainChunkData> buildTerrainChunks(const World& world) {
    const int kChunks = 8, kCells = 32;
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

WaterData buildWater() {
    const int kCells = 128;
    const float step = World::kSize / float(kCells);
    const float half = World::kSize * 0.5f;
    WaterData w;
    w.vertices.reserve((kCells + 1) * (kCells + 1) * 4);
    for (int j = 0; j <= kCells; ++j) {
        for (int i = 0; i <= kCells; ++i) {
            float x = -half + float(i) * step, z = -half + float(j) * step;
            w.vertices.push_back(x);
            w.vertices.push_back(0.0f);
            w.vertices.push_back(z);
            w.vertices.push_back(-World::height(x, z));
        }
    }
    const uint32_t row = kCells + 1;
    for (int j = 0; j < kCells; ++j) {
        for (int i = 0; i < kCells; ++i) {
            uint32_t a = j * row + i, b = (j + 1) * row + i, c = j * row + i + 1, d = (j + 1) * row + i + 1;
            w.indices.insert(w.indices.end(), {a, b, c, c, b, d});
        }
    }
    return w;
}

}  // namespace br
