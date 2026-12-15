#pragma once
#include <GLES3/gl3.h>
#include "character/Animator.h"
#include "math/Math.h"
#include "renderer/Mesh.h"
#include "renderer/Shader.h"
#include "renderer/Texture.h"

namespace br {

// Desenha o personagem do usuario (models/player.brp + player_base.jpg) com skinning na GPU (17 ossos) e a arma na mao.
class CharacterRenderer {
public:
    static constexpr float kScale = 1.8f;  // altura do modelo (1.0) -> metros
    bool init();
    void shutdown();
    bool loaded() const { return loaded_; }
    Animator& anim() { return anim_; }
    const Animator& anim() const { return anim_; }
    // matriz do modelo: pes em 'feet', virado para (sin yaw, 0, cos yaw)
    static Mat4 modelMatrix(const Vec3& feet, float yaw) { return Mat4::trs(feet, yaw, kScale) * Mat4::translate(Vec3(0, 0.5f, 0)); }
    // desenha com um esqueleto qualquer (jogador ou bots); tint multiplica a cor da textura
    void draw(const Animator& a, const Mat4& viewProj, const Mat4& model, const Vec3& lightDir, const Vec3& camPos, const Vec3& fog, float fogStart, float fogEnd, const Vec3& tint = Vec3(1, 1, 1));
    void draw(const Mat4& viewProj, const Mat4& model, const Vec3& lightDir, const Vec3& camPos, const Vec3& fog, float fogStart, float fogEnd) { draw(anim_, viewProj, model, lightDir, camPos, fog, fogStart, fogEnd); }
    void drawWeapon(const Animator& a, const Mat4& model, InstanceBuffer& scratch);  // usa o shader de objetos ja ativo
    void drawWeapon(const Mat4& model, InstanceBuffer& scratch) { drawWeapon(anim_, model, scratch); }

private:
    Animator anim_;
    Shader shader_;
    Texture tex_;
    GLuint vao_ = 0, vbo_ = 0, ibo_ = 0;
    GLsizei indexCount_ = 0;
    Mesh weaponMesh_;
    bool loaded_ = false;
};

MeshData makeRifleMesh();  // fuzil simples (espaco do modelo, empunhadura na origem, cano para +z)

}  // namespace br
