#pragma once
#include <GLES3/gl3.h>
#include <vector>
#include "renderer/MeshData.h"

namespace br {

// Dados por instancia: matriz do modelo (colunas) + cor de tinta
struct Instance {
    float m[16];
    float tint[3];
    float pad;
};

class InstanceBuffer {
public:
    void upload(const std::vector<Instance>& instances);
    void uploadOne(const Instance& instance);  // buffer dinamico (jogador)
    void destroy();
    GLuint vbo() const { return vbo_; }
    GLsizei count() const { return count_; }

private:
    GLuint vbo_ = 0;
    GLsizei count_ = 0;
};

class Mesh {
public:
    void upload(const MeshData& data);
    void draw(const InstanceBuffer& instances) const;
    void destroy();
    GLsizei indexCount() const { return indexCount_; }

private:
    GLuint vao_ = 0, vbo_ = 0, ibo_ = 0;
    GLsizei indexCount_ = 0;
};

}  // namespace br
