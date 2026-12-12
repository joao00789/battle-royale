#include "renderer/Renderer.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include "assets/ProceduralModels.h"
#include "core/Log.h"

namespace br {

namespace {

const Vec3 kFogColor(0.74f, 0.88f, 0.99f);
const Vec3 kLightDir = normalize(Vec3(-0.45f, -0.75f, -0.35f));
constexpr float kFogStart = 130.0f, kFogEnd = 330.0f;
constexpr float kCellSize = 48.0f;
constexpr int kGridN = 14;

const char* kWorldVS = R"(#version 300 es
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
layout(location = 3) in float aSway;
layout(location = 4) in vec4 aM0;
layout(location = 5) in vec4 aM1;
layout(location = 6) in vec4 aM2;
layout(location = 7) in vec4 aM3;
layout(location = 8) in vec3 aTint;
uniform mat4 uViewProj;
uniform float uTime;
out vec3 vNormal;
out vec3 vColor;
out vec3 vWorld;
void main() {
    mat4 model = mat4(aM0, aM1, aM2, aM3);
    vec4 world = model * vec4(aPos, 1.0);
    float ph = uTime * 1.6 + world.x * 0.35 + world.z * 0.27;
    world.x += sin(ph) * 0.12 * aSway;
    world.z += cos(ph * 0.9 + 1.3) * 0.09 * aSway;
    world.y += sin(ph * 1.7) * 0.03 * aSway;
    vNormal = mat3(model) * aNormal;
    vColor = aColor * aTint;
    vWorld = world.xyz;
    gl_Position = uViewProj * world;
}
)";

const char* kWorldFS = R"(#version 300 es
precision highp float;
in vec3 vNormal;
in vec3 vColor;
in vec3 vWorld;
uniform vec3 uLightDir;
uniform vec3 uCamPos;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogEnd;
uniform float uAlpha;
out vec4 outColor;
void main() {
    vec3 N = normalize(vNormal);
    float half_ = dot(N, -uLightDir) * 0.5 + 0.5;
    float lit = smoothstep(0.38, 0.66, half_);
    vec3 light = mix(vec3(0.55, 0.60, 0.80), vec3(1.10, 1.03, 0.90), lit);
    vec3 amb = mix(vec3(0.86, 0.86, 0.80), vec3(1.0, 1.02, 1.08), N.y * 0.5 + 0.5);
    vec3 col = vColor * light * amb;
    vec3 V = normalize(uCamPos - vWorld);
    float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    col += rim * 0.10 * vec3(1.0, 0.95, 0.8) * lit;
    float fog = smoothstep(uFogStart, uFogEnd, length(vWorld - uCamPos));
    col = mix(col, uFogColor, fog);
    outColor = vec4(col, uAlpha);
}
)";

const char* kWaterVS = R"(#version 300 es
layout(location = 0) in vec3 aPos;
layout(location = 1) in float aDepth;
uniform mat4 uViewProj;
uniform float uTime;
out vec3 vWorld;
out float vDepth;
void main() {
    vec3 p = aPos;
    p.y += 0.05 * sin(uTime * 1.2 + p.x * 0.15) + 0.04 * sin(uTime * 0.9 + p.z * 0.2);
    vWorld = p;
    vDepth = aDepth;
    gl_Position = uViewProj * vec4(p, 1.0);
}
)";

const char* kWaterFS = R"(#version 300 es
precision highp float;
in vec3 vWorld;
in float vDepth;
uniform float uTime;
uniform vec3 uCamPos;
uniform vec3 uLightDir;
uniform vec3 uFogColor;
out vec4 outColor;
void main() {
    float d = vDepth;
    float t = clamp(d / 6.0, 0.0, 1.0);
    vec3 shallow = vec3(0.42, 0.88, 0.82);
    vec3 deep = vec3(0.05, 0.36, 0.62);
    vec3 col = mix(shallow, deep, smoothstep(0.0, 1.0, sqrt(t)));
    float w1 = sin(vWorld.x * 0.9 + uTime * 1.3) * sin(vWorld.z * 0.8 - uTime * 1.1);
    float w2 = sin((vWorld.x + vWorld.z) * 0.5 + uTime * 0.8);
    col += 0.04 * w1 + 0.03 * w2;
    float band = 0.10 + 0.06 * sin(uTime * 1.2 + vWorld.x * 0.3 + vWorld.z * 0.2);
    float foam = 1.0 - smoothstep(band * 0.4, band, d);
    foam *= 0.65 + 0.35 * sin(vWorld.x * 2.1 + vWorld.z * 1.7 + uTime * 1.5);
    col = mix(col, vec3(1.0), clamp(foam, 0.0, 1.0) * 0.9);
    vec3 V = normalize(uCamPos - vWorld);
    vec3 n = normalize(vec3(0.12 * cos(vWorld.x * 1.3 + uTime), 1.0, 0.12 * cos(vWorld.z * 1.1 - uTime * 1.2)));
    vec3 H = normalize(-uLightDir + V);
    float spec = pow(max(dot(n, H), 0.0), 120.0);
    col += vec3(1.0, 0.95, 0.8) * spec * 0.8;
    float alpha = mix(0.50, 0.95, smoothstep(0.0, 3.0, d));
    alpha = max(alpha, clamp(foam, 0.0, 1.0));
    float fog = smoothstep(130.0, 330.0, length(vWorld - uCamPos));
    col = mix(col, uFogColor, fog);
    outColor = vec4(col, alpha);
}
)";

const char* kSkyVS = R"(#version 300 es
out vec2 vNdc;
void main() {
    vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    vNdc = p;
    gl_Position = vec4(p, 0.999, 1.0);
}
)";

const char* kSkyFS = R"(#version 300 es
precision highp float;
in vec2 vNdc;
uniform vec3 uFwd;
uniform vec3 uRight;
uniform vec3 uUp;
uniform vec2 uTan;
uniform vec3 uSunDir;
uniform float uTime;
uniform vec3 uFogColor;
out vec4 outColor;
void main() {
    vec3 dir = normalize(uFwd + uRight * (vNdc.x * uTan.x) + uUp * (vNdc.y * uTan.y));
    float e = dir.y;
    vec3 zenith = vec3(0.22, 0.50, 0.92);
    vec3 horizon = vec3(0.74, 0.88, 0.99);
    vec3 col = mix(horizon, zenith, smoothstep(0.0, 0.65, e));
    col = mix(col, uFogColor, 1.0 - smoothstep(-0.02, 0.12, e));
    float s = max(dot(dir, uSunDir), 0.0);
    col += vec3(1.0, 0.92, 0.7) * (pow(s, 600.0) * 2.0 + pow(s, 24.0) * 0.28);
    if (e > 0.02) {
        vec2 uv = dir.xz / (e + 0.25) * 1.3 + vec2(uTime * 0.012, 0.0);
        float c = sin(uv.x * 2.3) * sin(uv.y * 1.9 + 1.0) + 0.5 * sin(uv.x * 5.1 + uv.y * 3.3) + 0.25 * sin(uv.x * 11.0 - uv.y * 7.0);
        float m = smoothstep(0.45, 0.95, c) * smoothstep(0.02, 0.18, e);
        col = mix(col, vec3(0.97, 0.98, 1.0), m * 0.85);
    }
    outColor = vec4(col, 1.0);
}
)";

constexpr float kDrawDist[kCategoryCount] = {300.0f, 300.0f, 210.0f, 150.0f, 450.0f, 80.0f, 75.0f};
constexpr bool kDoubleSided[kCategoryCount] = {true, true, false, true, false, true, true};

Instance makeInstance(const Mat4& m, const Vec3& tint) {
    Instance in;
    std::memcpy(in.m, m.m, sizeof(in.m));
    in.tint[0] = tint.x; in.tint[1] = tint.y; in.tint[2] = tint.z;
    in.pad = 0.0f;
    return in;
}

}  // namespace

bool Renderer::init(const World& world) {
    if (!world_.build(kWorldVS, kWorldFS) || !water_.build(kWaterVS, kWaterFS) || !sky_.build(kSkyVS, kSkyFS)) return false;

    wu_.viewProj = world_.uniform("uViewProj"); wu_.time = world_.uniform("uTime");
    wu_.lightDir = world_.uniform("uLightDir"); wu_.camPos = world_.uniform("uCamPos");
    wu_.fogColor = world_.uniform("uFogColor"); wu_.fogStart = world_.uniform("uFogStart");
    wu_.fogEnd = world_.uniform("uFogEnd"); wu_.alpha = world_.uniform("uAlpha");
    waterViewProj_ = water_.uniform("uViewProj"); waterTime_ = water_.uniform("uTime");
    waterCam_ = water_.uniform("uCamPos"); waterLight_ = water_.uniform("uLightDir"); waterFog_ = water_.uniform("uFogColor");
    skyFwd_ = sky_.uniform("uFwd"); skyRight_ = sky_.uniform("uRight"); skyUp_ = sky_.uniform("uUp");
    skyTan_ = sky_.uniform("uTan"); skySun_ = sky_.uniform("uSunDir"); skyTime_ = sky_.uniform("uTime");
    skyFog_ = sky_.uniform("uFogColor");

    // modelos
    for (int c = 0; c < kCategoryCount; ++c)
        for (int v = 0; v < kVariantCount[c]; ++v) models_[c][v].upload(models::buildModel(c, v));
    playerMesh_.upload(models::playerCapsule());
    shadowMesh_.upload(models::shadowDisc());
    identity_.upload({makeInstance(Mat4::identity(), Vec3(1, 1, 1))});

    // terreno
    for (TerrainChunkData& d : buildTerrainChunks(world)) {
        Chunk ch;
        ch.mesh.upload(d.mesh);
        ch.center = d.center;
        ch.radius = d.radius;
        chunks_.push_back(std::move(ch));
    }

    // props agrupados por (categoria, variante, celula)
    std::map<uint64_t, std::vector<Instance>> groups;
    for (const Placement& p : world.props()) {
        int cx = std::max(0, std::min(kGridN - 1, int((p.pos.x + World::kSize * 0.5f) / kCellSize)));
        int cz = std::max(0, std::min(kGridN - 1, int((p.pos.z + World::kSize * 0.5f) / kCellSize)));
        uint64_t key = (uint64_t(p.category) << 48) | (uint64_t(p.variant) << 40) | (uint64_t(cx) << 20) | uint64_t(cz);
        groups[key].push_back(makeInstance(Mat4::trs(p.pos, p.yaw, p.scale), p.tint));
    }
    for (auto& kv : groups) {
        Batch b;
        b.category = int(kv.first >> 48);
        b.variant = int((kv.first >> 40) & 0xFF);
        int cx = int((kv.first >> 20) & 0xFFFFF), cz = int(kv.first & 0xFFFFF);
        b.center = Vec3(-World::kSize * 0.5f + (float(cx) + 0.5f) * kCellSize, 4.0f, -World::kSize * 0.5f + (float(cz) + 0.5f) * kCellSize);
        b.buf.upload(kv.second);
        batches_.push_back(std::move(b));
    }

    // agua
    WaterData w = buildWater();
    waterIndexCount_ = GLsizei(w.indices.size());
    glGenVertexArrays(1, &waterVao_);
    glGenBuffers(1, &waterVbo_);
    glGenBuffers(1, &waterIbo_);
    glBindVertexArray(waterVao_);
    glBindBuffer(GL_ARRAY_BUFFER, waterVbo_);
    glBufferData(GL_ARRAY_BUFFER, w.vertices.size() * sizeof(float), w.vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, waterIbo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, w.indices.size() * sizeof(uint32_t), w.indices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));
    glBindVertexArray(0);

    glGenVertexArrays(1, &emptyVao_);
    LOGI("Renderer: %zu blocos de terreno, %zu lotes de objetos", chunks_.size(), batches_.size());
    return true;
}

void Renderer::shutdown() {
    for (auto& row : models_) for (Mesh& m : row) m.destroy();
    playerMesh_.destroy(); shadowMesh_.destroy();
    for (Chunk& c : chunks_) c.mesh.destroy();
    chunks_.clear();
    for (Batch& b : batches_) b.buf.destroy();
    batches_.clear();
    identity_.destroy(); playerInst_.destroy(); shadowInst_.destroy();
    if (waterIbo_) glDeleteBuffers(1, &waterIbo_);
    if (waterVbo_) glDeleteBuffers(1, &waterVbo_);
    if (waterVao_) glDeleteVertexArrays(1, &waterVao_);
    if (emptyVao_) glDeleteVertexArrays(1, &emptyVao_);
    waterIbo_ = waterVbo_ = waterVao_ = emptyVao_ = 0;
    world_.destroy(); water_.destroy(); sky_.destroy();
}

void Renderer::resize(int width, int height) {
    width_ = std::max(width, 1);
    height_ = std::max(height, 1);
    glViewport(0, 0, width_, height_);
}

void Renderer::setCull(bool enabled) {
    if (enabled == cullEnabled_) return;
    cullEnabled_ = enabled;
    if (enabled) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
}

void Renderer::drawSky(const CameraParams& cam, float time) {
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    sky_.use();
    float tanY = std::tan(cam.fovY * 0.5f);
    glUniform3f(skyFwd_, cam.forward.x, cam.forward.y, cam.forward.z);
    glUniform3f(skyRight_, cam.right.x, cam.right.y, cam.right.z);
    glUniform3f(skyUp_, cam.up.x, cam.up.y, cam.up.z);
    glUniform2f(skyTan_, tanY * float(width_) / float(height_), tanY);
    Vec3 sun = kLightDir * -1.0f;
    glUniform3f(skySun_, sun.x, sun.y, sun.z);
    glUniform1f(skyTime_, time);
    glUniform3f(skyFog_, kFogColor.x, kFogColor.y, kFogColor.z);
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

void Renderer::drawWater(const Mat4& viewProj, const CameraParams& cam, float time) {
    water_.use();
    glUniformMatrix4fv(waterViewProj_, 1, GL_FALSE, viewProj.m);
    glUniform1f(waterTime_, time);
    glUniform3f(waterCam_, cam.pos.x, cam.pos.y, cam.pos.z);
    glUniform3f(waterLight_, kLightDir.x, kLightDir.y, kLightDir.z);
    glUniform3f(waterFog_, kFogColor.x, kFogColor.y, kFogColor.z);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    setCull(false);
    glBindVertexArray(waterVao_);
    glDrawElements(GL_TRIANGLES, waterIndexCount_, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void Renderer::render(const CameraParams& cam, const Vec3& playerPos, float playerYaw, float time) {
    glClearColor(kFogColor.x, kFogColor.y, kFogColor.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    cullEnabled_ = true;

    drawSky(cam, time);

    Mat4 proj = Mat4::perspective(cam.fovY, float(width_) / float(height_), cam.nearZ, cam.farZ);
    Mat4 viewProj = proj * cam.view;
    Frustum frustum;
    frustum.set(viewProj);

    world_.use();
    glUniformMatrix4fv(wu_.viewProj, 1, GL_FALSE, viewProj.m);
    glUniform1f(wu_.time, time);
    glUniform3f(wu_.lightDir, kLightDir.x, kLightDir.y, kLightDir.z);
    glUniform3f(wu_.camPos, cam.pos.x, cam.pos.y, cam.pos.z);
    glUniform3f(wu_.fogColor, kFogColor.x, kFogColor.y, kFogColor.z);
    glUniform1f(wu_.fogStart, kFogStart);
    glUniform1f(wu_.fogEnd, kFogEnd);
    glUniform1f(wu_.alpha, 1.0f);

    setCull(true);
    for (const Chunk& c : chunks_)
        if (frustum.sphereVisible(c.center, c.radius)) c.mesh.draw(identity_);

    for (const Batch& b : batches_) {
        float dx = b.center.x - cam.pos.x, dz = b.center.z - cam.pos.z;
        const float cellRadius = 50.0f;
        if (std::sqrt(dx * dx + dz * dz) - cellRadius > kDrawDist[b.category]) continue;
        if (!frustum.sphereVisible(b.center, cellRadius)) continue;
        setCull(!kDoubleSided[b.category]);
        models_[b.category][b.variant].draw(b.buf);
    }

    // jogador
    setCull(true);
    playerInst_.uploadOne(makeInstance(Mat4::trs(playerPos, playerYaw, 1.0f), Vec3(1, 1, 1)));
    playerMesh_.draw(playerInst_);

    drawWater(viewProj, cam, time);

    // sombra circular sob o jogador (transparente)
    world_.use();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    setCull(false);
    glUniform1f(wu_.alpha, 0.32f);
    shadowInst_.uploadOne(makeInstance(Mat4::translate(Vec3(playerPos.x, World::height(playerPos.x, playerPos.z) + 0.12f, playerPos.z)), Vec3(1, 1, 1)));
    shadowMesh_.draw(shadowInst_);
    glUniform1f(wu_.alpha, 1.0f);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

}  // namespace br
