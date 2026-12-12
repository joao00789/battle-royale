#pragma once
#include <cstdint>
#include <vector>

namespace br {

// Vertice do mundo: posicao, normal, cor, peso do balanco do vento
struct Vertex {
    float px, py, pz;
    float nx, ny, nz;
    float r, g, b;
    float sway;
};

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
};

}  // namespace br
