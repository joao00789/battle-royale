#pragma once
#include <GLES3/gl3.h>
#include <vector>
#include "math/Math.h"
#include "renderer/Shader.h"
#include "world/World.h"

namespace br {

// Terreno em blocos de 64 m com 3 niveis de detalhe (passo 1, 2 e 4 celulas) e "saias" que escondem fendas entre niveis.
// Os 3 buffers de indices sao compartilhados por todos os blocos. Vertice compacto: 20 bytes.
class TerrainRenderer {
public:
    bool init(const World& world);
    void shutdown();
    // uniformes do shader do terreno ja devem estar definidos; so desenha os blocos
    void draw(const Frustum& frustum, const Vec3& camPos, float lodScale);
    int lastDrawn() const { return drawn_; }
    size_t vertexBytes() const { return vertexBytes_; }

private:
    struct Chunk { GLuint vao = 0, vbo = 0; Vec3 center; float radius = 0; };
    std::vector<Chunk> chunks_;
    GLuint ibo_[3] = {0, 0, 0};
    GLsizei indexCount_[3] = {0, 0, 0};
    int drawn_ = 0;
    size_t vertexBytes_ = 0;
};

}  // namespace br
