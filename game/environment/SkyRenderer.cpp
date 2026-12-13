#include "environment/SkyRenderer.h"
#include <cmath>
#include "core/Log.h"
#include "shaders/Shaders.h"

namespace br {

bool SkyRenderer::init(Quality q) {
    if (!shader_.build(shaders::kSkyVS, shaders::kSkyFS)) return false;
    uFwd_ = shader_.uniform("uFwd"); uRight_ = shader_.uniform("uRight"); uUp_ = shader_.uniform("uUp");
    uTan_ = shader_.uniform("uTan"); uTime_ = shader_.uniform("uTime"); uFog_ = shader_.uniform("uFogColor");
    uSky_ = shader_.uniform("uSky");
    int ds = qualityPreset(q).skyDownscale;
    if (!tex_.loadImage("skybox/anime_day_cloudy_top.png", ds, true)) {
        LOGE("Ceu: textura nao carregou; usando cor lisa");
    } else {
        const float* s = tex_.lastSampleRGB();
        horizon_ = Vec3(s[0], s[1], s[2]);
    }
    glGenVertexArrays(1, &vao_);
    return true;
}

void SkyRenderer::draw(const CameraParams& cam, int width, int height, float time) {
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    shader_.use();
    float tanY = std::tan(cam.fovY * 0.5f);
    glUniform3f(uFwd_, cam.forward.x, cam.forward.y, cam.forward.z);
    glUniform3f(uRight_, cam.right.x, cam.right.y, cam.right.z);
    glUniform3f(uUp_, cam.up.x, cam.up.y, cam.up.z);
    glUniform2f(uTan_, tanY * float(width) / float(height), tanY);
    glUniform1f(uTime_, time);
    glUniform3f(uFog_, horizon_.x, horizon_.y, horizon_.z);
    glUniform1i(uSky_, 0);
    tex_.bind(0);
    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

void SkyRenderer::shutdown() {
    tex_.destroy();
    shader_.destroy();
    if (vao_) glDeleteVertexArrays(1, &vao_);
    vao_ = 0;
}

}  // namespace br
