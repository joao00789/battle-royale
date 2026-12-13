#pragma once
#include <GLES3/gl3.h>
#include <vector>
#include "camera/Camera.h"
#include "renderer/Quality.h"
#include "renderer/Shader.h"
#include "renderer/Texture.h"
#include "water/WaterBodies.h"
#include "world/World.h"

namespace br {

// Estilo de cada tipo de corpo d'agua (cada um tem ondas, cores e espuma proprias)
struct WaterStyle {
    float waveAmp, waveFreq, waveSpeed, flowSpeed;
    Vec3 shallow, mid, deep;
    float maxDepth, foamWidth, opacityShallow, opacityDeep;
};
WaterStyle waterStyle(WaterKind kind);

// Agua em estilo anime: oceano (aneis que acompanham a camera), lagos/lagoas (discos) e rios/riachos (faixas com correnteza).
// A profundidade e lida POR PIXEL de um mapa de alturas R16F do terreno: a linha da margem e a espuma acompanham a areia
// sem serrilhado. Ordem: desenhar depois de terreno e objetos opacos (mistura alfa, sem escrever profundidade).
class WaterRenderer {
public:
    bool init(const World& world, const Texture& sky, Quality q);
    void shutdown();
    void draw(const Mat4& viewProj, const CameraParams& cam, float time, const Vec3& lightDir, const Vec3& fogColor, float fogStart, float fogEnd);

private:
    struct Batch { GLuint vao = 0, vbo = 0, ibo = 0; GLsizei count = 0; WaterKind kind; bool followCamera = false; };
    void buildOcean(int cells);
    void buildLakes();
    void buildRivers();
    void upload(Batch& b, const std::vector<float>& verts, const std::vector<uint32_t>& idx);
    void bindStyle(WaterKind kind);

    Shader shader_;
    Texture heightTex_;
    const Texture* sky_ = nullptr;
    Quality quality_ = Quality::Medium;
    std::vector<Batch> batches_;
    GLint u_[24];
    bool reflect_ = true, detail_ = true;
};

}  // namespace br
