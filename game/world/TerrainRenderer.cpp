#include "world/TerrainRenderer.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <thread>
#include "core/Log.h"

namespace br {

namespace {

constexpr int kChunkCells = 32;
constexpr int kChunks = World::kGridCells / kChunkCells;   // 20
constexpr int kRow = kChunkCells + 1;                      // 33
constexpr int kBorder = 4 * kChunkCells;                   // 128 vertices na borda
constexpr int kVerts = kRow * kRow + kBorder;              // grade + copias rebaixadas da borda
constexpr float kSkirt = 2.5f;

struct TVertex {
    float x, y, z;
    int8_t nx, ny, nz, nw;
    uint8_t r, g, b, a;
};

// ordem dos vertices da borda (percurso fechado) -> indice na grade 33x33
int borderGridIndex(int k) {
    int i, j;
    if (k < kChunkCells) { i = k; j = 0; }
    else if (k < 2 * kChunkCells) { i = kChunkCells; j = k - kChunkCells; }
    else if (k < 3 * kChunkCells) { i = kChunkCells - (k - 2 * kChunkCells); j = kChunkCells; }
    else { i = 0; j = kChunkCells - (k - 3 * kChunkCells); }
    return j * kRow + i;
}

uint8_t u8(float v) { return uint8_t(clampf(v, 0.0f, 1.0f) * 255.0f + 0.5f); }
int8_t s8(float v) { return int8_t(std::lround(clampf(v, -1.0f, 1.0f) * 127.0f)); }

void buildIndices(int stride, std::vector<uint16_t>& out) {
    for (int j = 0; j < kChunkCells; j += stride)
        for (int i = 0; i < kChunkCells; i += stride) {
            uint16_t a = uint16_t(j * kRow + i), b = uint16_t((j + stride) * kRow + i);
            uint16_t c = uint16_t(j * kRow + i + stride), d = uint16_t((j + stride) * kRow + i + stride);
            out.insert(out.end(), {a, b, c, c, b, d});
        }
    // saia: liga cada par de vertices da borda (no passo do nivel) as copias rebaixadas, nos dois sentidos de desenho
    for (int k = 0; k < kBorder; k += stride) {
        int k2 = (k + stride) % kBorder;
        uint16_t a = uint16_t(borderGridIndex(k)), b = uint16_t(borderGridIndex(k2));
        uint16_t a2 = uint16_t(kRow * kRow + k), b2 = uint16_t(kRow * kRow + k2);
        out.insert(out.end(), {a, b, a2, b, b2, a2});
    }
}

}  // namespace

bool TerrainRenderer::init(const World& world) {
    const std::vector<float>& g = world.heightGrid();
    if (g.empty()) return false;
    const int N = World::kGridN;
    const float half = World::kSize * 0.5f;

    // buffers de indices compartilhados
    for (int l = 0; l < 3; ++l) {
        std::vector<uint16_t> idx;
        buildIndices(1 << l, idx);
        indexCount_[l] = GLsizei(idx.size());
        glGenBuffers(1, &ibo_[l]);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo_[l]);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(idx.size() * sizeof(uint16_t)), idx.data(), GL_STATIC_DRAW);
    }

    // vertices de todos os blocos, em paralelo (a cor do chao e a parte cara)
    std::vector<std::vector<TVertex>> data(size_t(kChunks) * kChunks);
    chunks_.assign(data.size(), Chunk());
    std::atomic<int> next{0};
    auto work = [&]() {
        for (;;) {
            int ci = next.fetch_add(1);
            if (ci >= kChunks * kChunks) break;
            int cx = ci % kChunks, cz = ci / kChunks;
            std::vector<TVertex>& vs = data[size_t(ci)];
            vs.resize(size_t(kVerts));
            float minY = 1e9f, maxY = -1e9f;
            for (int j = 0; j <= kChunkCells; ++j)
                for (int i = 0; i <= kChunkCells; ++i) {
                    int gi = cx * kChunkCells + i, gj = cz * kChunkCells + j;
                    float h = g[size_t(gj) * N + gi];
                    float hl = g[size_t(gj) * N + std::max(gi - 1, 0)], hr = g[size_t(gj) * N + std::min(gi + 1, N - 1)];
                    float hd = g[size_t(std::max(gj - 1, 0)) * N + gi], hu = g[size_t(std::min(gj + 1, N - 1)) * N + gi];
                    float dx = (hr - hl) / (2.0f * World::kCell), dz = (hu - hd) / (2.0f * World::kCell);
                    Vec3 nrm = normalize(Vec3(-dx, 1.0f, -dz));
                    float x = -half + float(gi) * World::kCell, z = -half + float(gj) * World::kCell;
                    Vec3 col = world.terrainColor(x, z, h, std::sqrt(dx * dx + dz * dz));
                    TVertex v{x, h, z, s8(nrm.x), s8(nrm.y), s8(nrm.z), 0, u8(col.x), u8(col.y), u8(col.z), 255};
                    vs[size_t(j * kRow + i)] = v;
                    minY = std::min(minY, h); maxY = std::max(maxY, h);
                }
            for (int k = 0; k < kBorder; ++k) {
                TVertex v = vs[size_t(borderGridIndex(k))];
                v.y -= kSkirt;
                vs[size_t(kRow * kRow + k)] = v;
            }
            Chunk& ch = chunks_[size_t(ci)];
            float size = float(kChunkCells) * World::kCell;
            ch.center = Vec3(-half + (float(cx) + 0.5f) * size, (minY + maxY) * 0.5f, -half + (float(cz) + 0.5f) * size);
            float hy = (maxY - minY) * 0.5f + kSkirt;
            ch.radius = std::sqrt(2.0f * (size * 0.5f) * (size * 0.5f) + hy * hy) + 1.0f;
        }
    };
    unsigned nt = std::max(1u, std::min(4u, std::thread::hardware_concurrency()));
    std::vector<std::thread> th;
    for (unsigned t = 0; t < nt; ++t) th.emplace_back(work);
    for (std::thread& t : th) t.join();

    // envia para a GPU (so o contexto GL, nesta thread)
    for (size_t ci = 0; ci < data.size(); ++ci) {
        Chunk& ch = chunks_[ci];
        glGenVertexArrays(1, &ch.vao);
        glGenBuffers(1, &ch.vbo);
        glBindVertexArray(ch.vao);
        glBindBuffer(GL_ARRAY_BUFFER, ch.vbo);
        glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(data[ci].size() * sizeof(TVertex)), data[ci].data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(TVertex), reinterpret_cast<void*>(offsetof(TVertex, x)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_BYTE, GL_TRUE, sizeof(TVertex), reinterpret_cast<void*>(offsetof(TVertex, nx)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(TVertex), reinterpret_cast<void*>(offsetof(TVertex, r)));
        glBindVertexArray(0);
        vertexBytes_ += data[ci].size() * sizeof(TVertex);
        std::vector<TVertex>().swap(data[ci]);
    }
    LOGI("Terreno: %zu blocos, %.1f MB de vertices", chunks_.size(), double(vertexBytes_) / (1024.0 * 1024.0));
    return true;
}

void TerrainRenderer::draw(const Frustum& frustum, const Vec3& cam, float lodScale) {
    drawn_ = 0;
    for (const Chunk& c : chunks_) {
        if (!frustum.sphereVisible(c.center, c.radius)) continue;
        float dx = c.center.x - cam.x, dz = c.center.z - cam.z;
        float d = std::sqrt(dx * dx + dz * dz) / lodScale;
        int lod = d < 150.0f ? 0 : (d < 320.0f ? 1 : 2);
        glBindVertexArray(c.vao);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo_[lod]);
        glDrawElements(GL_TRIANGLES, indexCount_[lod], GL_UNSIGNED_SHORT, nullptr);
        ++drawn_;
    }
    glBindVertexArray(0);
}

void TerrainRenderer::shutdown() {
    for (Chunk& c : chunks_) {
        if (c.vbo) glDeleteBuffers(1, &c.vbo);
        if (c.vao) glDeleteVertexArrays(1, &c.vao);
    }
    chunks_.clear();
    for (GLuint& b : ibo_) { if (b) glDeleteBuffers(1, &b); b = 0; }
    vertexBytes_ = 0;
}

}  // namespace br
