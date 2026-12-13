#include "renderer/Renderer.h"
#include <cmath>
#include <cstring>
#include "assets/ProceduralModels.h"
#include "core/Log.h"
#include "shaders/Shaders.h"

namespace br {

namespace {
const Vec3 kLightDir = normalize(Vec3(-0.45f, -0.75f, -0.35f));

Instance makeInstance(const Mat4& m) {
    Instance in;
    std::memcpy(in.m, m.m, sizeof(in.m));
    in.tint[0] = in.tint[1] = in.tint[2] = 1.0f;
    in.pad = 0.0f;
    return in;
}
}  // namespace

Renderer::Uniforms Renderer::locate(const Shader& s) {
    Uniforms u;
    u.viewProj = s.uniform("uViewProj"); u.time = s.uniform("uTime");
    u.lightDir = s.uniform("uLightDir"); u.camPos = s.uniform("uCamPos");
    u.fogColor = s.uniform("uFogColor"); u.fogStart = s.uniform("uFogStart");
    u.fogEnd = s.uniform("uFogEnd"); u.alpha = s.uniform("uAlpha");
    return u;
}

void Renderer::applyCommon(const Uniforms& u, const Mat4& viewProj, const CameraParams& cam, float time, const Vec3& fog) const {
    glUniformMatrix4fv(u.viewProj, 1, GL_FALSE, viewProj.m);
    glUniform1f(u.time, time);
    glUniform3f(u.lightDir, kLightDir.x, kLightDir.y, kLightDir.z);
    glUniform3f(u.camPos, cam.pos.x, cam.pos.y, cam.pos.z);
    glUniform3f(u.fogColor, fog.x, fog.y, fog.z);
    glUniform1f(u.fogStart, qs_.fogEnd * 0.38f);
    glUniform1f(u.fogEnd, qs_.fogEnd);
    glUniform1f(u.alpha, 1.0f);
}

bool Renderer::init(const World& world, Quality quality) {
    world_ = &world;
    quality_ = quality;
    qs_ = qualityPreset(quality);
    if (!prop_.build(shaders::kPropVS, shaders::kPropFS)) return false;
    if (!terrainShader_.build(shaders::kTerrainVS, shaders::kTerrainFS)) return false;
    pu_ = locate(prop_);
    tu_ = locate(terrainShader_);
    if (!sky_.init(quality)) return false;
    if (!terrain_.init(world)) return false;
    if (!vegetation_.init(world, quality)) return false;
    if (!water_.init(world, sky_.texture(), quality)) return false;
    playerMesh_.upload(models::playerCapsule());
    shadowMesh_.upload(models::shadowDisc());
    return true;
}

void Renderer::setQuality(Quality q) {
    if (q == quality_) return;
    quality_ = q;
    qs_ = qualityPreset(q);
    vegetation_.setQuality(q);
    water_.shutdown();
    water_.init(*world_, sky_.texture(), q);
}

void Renderer::shutdown() {
    water_.shutdown();
    vegetation_.shutdown();
    terrain_.shutdown();
    sky_.shutdown();
    playerMesh_.destroy(); shadowMesh_.destroy();
    playerInst_.destroy(); shadowInst_.destroy();
}

void Renderer::resize(int width, int height) {
    width_ = width > 0 ? width : 1;
    height_ = height > 0 ? height : 1;
    glViewport(0, 0, width_, height_);
}

void Renderer::render(const CameraParams& camIn, const Vec3& playerPos, float playerYaw, float time) {
    CameraParams cam = camIn;
    cam.farZ = qs_.farZ;
    const Vec3 fog = sky_.horizonColor();
    glClearColor(fog.x, fog.y, fog.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);

    Mat4 proj = Mat4::perspective(cam.fovY, float(width_) / float(height_), cam.nearZ, cam.farZ);
    Mat4 viewProj = proj * cam.view;
    Frustum frustum;
    frustum.set(viewProj);

    sky_.draw(cam, width_, height_, time);

    // terreno (sem culling: as saias fecham as fendas entre niveis de detalhe)
    terrainShader_.use();
    applyCommon(tu_, viewProj, cam, time, fog);
    glDisable(GL_CULL_FACE);
    terrain_.draw(frustum, cam.pos, 1.0f);
    glEnable(GL_CULL_FACE);

    // vegetacao, rochas, casas
    prop_.use();
    applyCommon(pu_, viewProj, cam, time, fog);
    vegetation_.draw(cam, frustum);

    // jogador
    glEnable(GL_CULL_FACE);
    playerInst_.uploadOne(makeInstance(Mat4::trs(playerPos, playerYaw, 1.0f)));
    playerMesh_.draw(playerInst_);

    // agua (mistura alfa, depois dos opacos)
    water_.draw(viewProj, cam, time, kLightDir, fog, qs_.fogEnd * 0.38f, qs_.fogEnd);

    // sombra circular sob o jogador
    prop_.use();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glUniform1f(pu_.alpha, 0.32f);
    float gy = world_->groundHeight(playerPos.x, playerPos.z, playerPos.y);
    shadowInst_.uploadOne(makeInstance(Mat4::translate(Vec3(playerPos.x, gy + 0.08f, playerPos.z))));
    shadowMesh_.draw(shadowInst_);
    glUniform1f(pu_.alpha, 1.0f);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
}

}  // namespace br
