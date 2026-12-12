#pragma once
#include "math/Math.h"
#include "renderer/Mesh.h"
#include "renderer/Shader.h"

namespace br {

// Renderizador Forward (Fase 1): cena de teste com terreno ondulado e cubos iluminados.
class Renderer {
public:
    bool init();
    void shutdown();
    void resize(int width, int height);
    void orbit(float deltaYaw, float deltaPitch);
    void render(float timeSeconds);

    static float terrainHeight(float x, float z);

private:
    void drawMesh(const Mesh& mesh, const Mat4& model, const Mat4& viewProj, const Vec3& color) const;

    Shader shader_;
    Mesh ground_, cube_;
    int width_ = 1, height_ = 1;
    float yaw_ = 0.6f, pitch_ = 0.5f, distance_ = 40.0f;
    Vec3 camPos_;
    GLint uMVP_ = -1, uModel_ = -1, uColor_ = -1, uLight_ = -1, uCam_ = -1, uFog_ = -1;
};

}  // namespace br
