#include "character/CharacterRenderer.h"
#include <cstring>
#include "core/Assets.h"
#include "core/Log.h"
#include "renderer/MeshBuilder.h"
#include "shaders/Shaders.h"

namespace br {

namespace {
#pragma pack(push, 1)
struct SkinVertex { float p[3]; int8_t n[3]; uint8_t pad; float uv[2]; uint8_t j[4]; uint8_t w[4]; };
#pragma pack(pop)
static_assert(sizeof(SkinVertex) == 32, "formato .brp");
Vec3 C(float r, float g, float b) { return Vec3(r, g, b); }
}  // namespace

MeshData makeRifleMesh() {
    Builder b;
    const Vec3 dark = C(0.16f, 0.17f, 0.20f), top = C(0.30f, 0.32f, 0.38f), wood = C(0.45f, 0.30f, 0.18f), woodT = C(0.58f, 0.40f, 0.24f);
    b.box(Vec3(-0.014f, -0.02f, -0.02f), Vec3(0.014f, 0.022f, 0.30f), dark, top);        // corpo
    b.box(Vec3(-0.010f, -0.008f, 0.30f), Vec3(0.010f, 0.012f, 0.40f), dark, top);        // cano
    b.box(Vec3(-0.017f, -0.024f, 0.10f), Vec3(0.017f, -0.004f, 0.22f), wood, woodT);     // guarda-mao
    b.box(Vec3(-0.013f, -0.075f, -0.035f), Vec3(0.013f, -0.02f, -0.005f), dark, top);    // empunhadura
    b.box(Vec3(-0.013f, -0.085f, 0.05f), Vec3(0.013f, -0.02f, 0.085f), dark, top);       // carregador
    b.box(Vec3(-0.015f, -0.03f, -0.115f), Vec3(0.015f, 0.025f, -0.02f), wood, woodT);    // coronha
    b.box(Vec3(-0.004f, 0.022f, 0.24f), Vec3(0.004f, 0.036f, 0.25f), dark, top);         // massa de mira
    b.box(Vec3(-0.004f, 0.022f, 0.02f), Vec3(0.004f, 0.034f, 0.03f), dark, top);
    return b.data;
}

bool CharacterRenderer::init() {
    weaponMesh_.upload(makeRifleMesh());
    std::vector<uint8_t> f;
    if (!assets::read("models/player.brp", f) || f.size() < 12 || std::memcmp(f.data(), "BRP1", 4) != 0) {
        LOGI("Personagem GLB ausente (models/player.brp): sem modelo do jogador");
        return true;  // o jogo continua (a arma/testes nao dependem do modelo)
    }
    uint32_t nv, ni; std::memcpy(&nv, f.data() + 4, 4); std::memcpy(&ni, f.data() + 8, 4);
    size_t off = 12;
    if (f.size() < off + size_t(nv) * 32 + size_t(ni) * 2) return true;
    if (!shader_.build(shaders::kSkinVS, shaders::kSkinFS)) return false;
    tex_.loadImage("models/player_base.jpg", 1, false);
    glGenVertexArrays(1, &vao_); glGenBuffers(1, &vbo_); glGenBuffers(1, &ibo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(nv) * 32, f.data() + off, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_BYTE, GL_TRUE, 32, (void*)12);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 32, (void*)16);
    glEnableVertexAttribArray(3); glVertexAttribIPointer(3, 4, GL_UNSIGNED_BYTE, 32, (void*)24);
    glEnableVertexAttribArray(4); glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, 32, (void*)28);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(ni) * 2, f.data() + off + size_t(nv) * 32, GL_STATIC_DRAW);
    glBindVertexArray(0);
    indexCount_ = GLsizei(ni);
    loaded_ = true;
    LOGI("Personagem: %u vertices, %u triangulos", nv, ni / 3);
    return true;
}

void CharacterRenderer::shutdown() {
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (ibo_) glDeleteBuffers(1, &ibo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    vbo_ = ibo_ = vao_ = 0;
    shader_.destroy(); tex_.destroy(); weaponMesh_.destroy();
    loaded_ = false;
}

void CharacterRenderer::draw(const Animator& anim, const Mat4& viewProj, const Mat4& model, const Vec3& lightDir, const Vec3& camPos, const Vec3& fog, float fogStart, float fogEnd, const Vec3& tint) {
    if (!loaded_) return;
    shader_.use();
    glUniformMatrix4fv(shader_.uniform("uViewProj"), 1, GL_FALSE, viewProj.m);
    glUniformMatrix4fv(shader_.uniform("uModel"), 1, GL_FALSE, model.m);
    glUniformMatrix4fv(shader_.uniform("uBones"), kBoneCount, GL_FALSE, anim.skin()[0].m);
    glUniform3f(shader_.uniform("uTint"), tint.x, tint.y, tint.z);
    glUniform3f(shader_.uniform("uLightDir"), lightDir.x, lightDir.y, lightDir.z);
    glUniform3f(shader_.uniform("uCamPos"), camPos.x, camPos.y, camPos.z);
    glUniform3f(shader_.uniform("uFogColor"), fog.x, fog.y, fog.z);
    glUniform1f(shader_.uniform("uFogStart"), fogStart);
    glUniform1f(shader_.uniform("uFogEnd"), fogEnd);
    glUniform1i(shader_.uniform("uTex"), 0);
    tex_.bind(0);
    glDisable(GL_CULL_FACE);  // o modelo e double-sided (capuz, cabelo)
    glBindVertexArray(vao_);
    glDrawElements(GL_TRIANGLES, indexCount_, GL_UNSIGNED_SHORT, nullptr);
    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);
}

void CharacterRenderer::drawWeapon(const Animator& anim, const Mat4& model, InstanceBuffer& scratch) {
    if (!anim.weaponVisible()) return;
    Mat4 m = model * anim.weaponMatrix();
    Instance in;
    std::memcpy(in.m, m.m, sizeof(in.m));
    in.tint[0] = in.tint[1] = in.tint[2] = 1.0f; in.pad = 0.0f;
    scratch.uploadOne(in);
    weaponMesh_.draw(scratch);
}

}  // namespace br
