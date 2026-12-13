#pragma once
#include <GLES3/gl3.h>
#include "camera/Camera.h"
#include "renderer/Quality.h"
#include "renderer/Shader.h"
#include "renderer/Texture.h"

namespace br {

// Ceu: panorama equiretangular "anime-day-cloudy" (android/app/src/main/assets/skybox). Uma unica textura + triangulo de tela cheia.
// Tambem entrega a cor media do horizonte, usada na neblina para a transicao ceu/terreno ser continua.
class SkyRenderer {
public:
    bool init(Quality q);
    void shutdown();
    void draw(const CameraParams& cam, int width, int height, float time);
    const Texture& texture() const { return tex_; }
    Vec3 horizonColor() const { return horizon_; }

private:
    Shader shader_;
    Texture tex_;
    GLuint vao_ = 0;
    GLint uFwd_ = -1, uRight_ = -1, uUp_ = -1, uTan_ = -1, uTime_ = -1, uFog_ = -1, uSky_ = -1;
    Vec3 horizon_{0.70f, 0.85f, 0.99f};
};

}  // namespace br
