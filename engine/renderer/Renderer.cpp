#include "renderer/Renderer.h"
#include "core/Log.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace br {

static const char* kVertexSrc = R"(#version 300 es
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform mat4 uMVP;
uniform mat4 uModel;
out vec3 vNormal;
out vec3 vWorld;
void main() {
    vNormal = mat3(uModel) * aNormal;   // escala uniforme apenas
    vWorld = (uModel * vec4(aPos, 1.0)).xyz;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

static const char* kFragmentSrc = R"(#version 300 es
precision highp float;
in vec3 vNormal;
in vec3 vWorld;
uniform vec3 uColor;
uniform vec3 uLightDir;   // direcao da luz (apontando da luz para a cena)
uniform vec3 uCamPos;
uniform vec3 uFogColor;
out vec4 outColor;
void main() {
    vec3 n = normalize(vNormal);
    float diff = max(dot(n, -uLightDir), 0.0);
    vec3 ambient = mix(vec3(0.35, 0.38, 0.30), vec3(0.62, 0.76, 0.92), n.y * 0.5 + 0.5);
    vec3 color = uColor * (ambient * 0.55 + vec3(1.0, 0.95, 0.80) * diff * 0.85);
    float fog = clamp((length(vWorld - uCamPos) - 60.0) / 140.0, 0.0, 1.0);
    outColor = vec4(mix(color, uFogColor, fog), 1.0);
}
)";

static const Vec3 kFogColor(0.62f, 0.78f, 0.92f);

float Renderer::terrainHeight(float x, float z) {
    return 2.5f * std::sin(x * 0.05f) * std::cos(z * 0.045f) + 1.2f * std::sin(x * 0.13f + z * 0.10f);
}

static void buildCube(Mesh& mesh) {
    struct Face { Vec3 n, u, v; };
    const Face faces[6] = {
        {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}},  {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
        {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}},  {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},  {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}}};
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    const float h = 0.5f;
    const float su[4] = {-1, 1, 1, -1}, sv[4] = {-1, -1, 1, 1};
    for (const Face& f : faces) {
        uint32_t base = static_cast<uint32_t>(verts.size());
        for (int i = 0; i < 4; ++i) {
            Vec3 p = (f.n + f.u * su[i] + f.v * sv[i]) * h;
            verts.push_back({p.x, p.y, p.z, f.n.x, f.n.y, f.n.z});
        }
        idx.insert(idx.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
    mesh.upload(verts, idx);
}

static void buildGround(Mesh& mesh, float size, int segments) {
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    const float step = size / segments;
    const float e = 0.5f;
    for (int j = 0; j <= segments; ++j) {
        for (int i = 0; i <= segments; ++i) {
            float x = -size * 0.5f + i * step, z = -size * 0.5f + j * step;
            float dhdx = (Renderer::terrainHeight(x + e, z) - Renderer::terrainHeight(x - e, z)) / (2 * e);
            float dhdz = (Renderer::terrainHeight(x, z + e) - Renderer::terrainHeight(x, z - e)) / (2 * e);
            Vec3 n = normalize(Vec3(-dhdx, 1.0f, -dhdz));
            verts.push_back({x, Renderer::terrainHeight(x, z), z, n.x, n.y, n.z});
        }
    }
    const uint32_t row = static_cast<uint32_t>(segments + 1);
    for (int j = 0; j < segments; ++j) {
        for (int i = 0; i < segments; ++i) {
            uint32_t a = j * row + i, b = (j + 1) * row + i, c = j * row + i + 1, d = (j + 1) * row + i + 1;
            idx.insert(idx.end(), {a, b, c, c, b, d});
        }
    }
    mesh.upload(verts, idx);
}

bool Renderer::init() {
    if (!shader_.build(kVertexSrc, kFragmentSrc)) return false;
    uMVP_ = shader_.uniform("uMVP");
    uModel_ = shader_.uniform("uModel");
    uColor_ = shader_.uniform("uColor");
    uLight_ = shader_.uniform("uLightDir");
    uCam_ = shader_.uniform("uCamPos");
    uFog_ = shader_.uniform("uFogColor");

    buildCube(cube_);
    buildGround(ground_, 400.0f, 128);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    LOGI("Renderer inicializado");
    return true;
}

void Renderer::shutdown() {
    ground_.destroy();
    cube_.destroy();
    shader_.destroy();
}

void Renderer::resize(int width, int height) {
    width_ = std::max(width, 1);
    height_ = std::max(height, 1);
    glViewport(0, 0, width_, height_);
}

void Renderer::orbit(float deltaYaw, float deltaPitch) {
    yaw_ += deltaYaw;
    pitch_ = std::clamp(pitch_ + deltaPitch, 0.1f, 1.45f);
}

void Renderer::drawMesh(const Mesh& mesh, const Mat4& model, const Mat4& viewProj, const Vec3& color) const {
    Mat4 mvp = viewProj * model;
    glUniformMatrix4fv(uMVP_, 1, GL_FALSE, mvp.m);
    glUniformMatrix4fv(uModel_, 1, GL_FALSE, model.m);
    glUniform3f(uColor_, color.x, color.y, color.z);
    mesh.draw();
}

void Renderer::render(float t) {
    glClearColor(kFogColor.x, kFogColor.y, kFogColor.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    Vec3 target(0, 1, 0);
    camPos_ = target + Vec3(std::cos(pitch_) * std::sin(yaw_), std::sin(pitch_), std::cos(pitch_) * std::cos(yaw_)) * distance_;
    Mat4 proj = Mat4::perspective(1.0f, static_cast<float>(width_) / height_, 0.3f, 600.0f);
    Mat4 view = Mat4::lookAt(camPos_, target, Vec3(0, 1, 0));
    Mat4 viewProj = proj * view;

    shader_.use();
    Vec3 light = normalize(Vec3(-0.5f, -1.0f, -0.35f));
    glUniform3f(uLight_, light.x, light.y, light.z);
    glUniform3f(uCam_, camPos_.x, camPos_.y, camPos_.z);
    glUniform3f(uFog_, kFogColor.x, kFogColor.y, kFogColor.z);

    drawMesh(ground_, Mat4::identity(), viewProj, Vec3(0.42f, 0.66f, 0.30f));

    // Cubo central girando
    drawMesh(cube_, Mat4::translate(Vec3(0, terrainHeight(0, 0) + 1.5f, 0)) * Mat4::rotateY(t) * Mat4::scale(3.0f), viewProj,
             Vec3(0.85f, 0.35f, 0.25f));

    // Anel de cubos marcando o relevo (apenas teste da Fase 1)
    for (int i = 0; i < 12; ++i) {
        float a = i * 6.2831853f / 12.0f;
        float x = std::cos(a) * 25.0f, z = std::sin(a) * 25.0f;
        drawMesh(cube_, Mat4::translate(Vec3(x, terrainHeight(x, z) + 1.0f, z)) * Mat4::scale(2.0f), viewProj,
                 Vec3(0.90f, 0.82f, 0.60f));
    }
}

}  // namespace br
