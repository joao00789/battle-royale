#pragma once
#include <GLES3/gl3.h>
#include <cstdint>
#include <vector>

namespace br {

struct Vertex {
    float px, py, pz;  // posicao
    float nx, ny, nz;  // normal
};

class Mesh {
public:
    void upload(const std::vector<Vertex>& vertices, const std::vector<uint32_t>& indices);
    void draw() const;
    void destroy();

private:
    GLuint vao_ = 0, vbo_ = 0, ibo_ = 0;
    GLsizei indexCount_ = 0;
};

}  // namespace br
