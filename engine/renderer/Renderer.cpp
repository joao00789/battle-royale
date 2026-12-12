#include "renderer/Renderer.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include "assets/ProceduralModels.h"
#include "core/Log.h"
#include "platform/Assets.h"

namespace br {

namespace {

const Vec3 kLightDir = normalize(Vec3(-0.45f, -0.75f, -0.35f));
constexpr float kTreeLodDist = 70.0f;  // alem disso (distancia ao centro da celula) as arvores usam o modelo simples
constexpr float kFogStart = 130.0f, kFogEnd = 360.0f;
constexpr float kCellSize = 48.0f;
constexpr int kGridN = int(World::kSize / kCellSize) + 1;
constexpr float kSkyFileHeight = 1088.0f, kSkyFullHeight = 2048.0f;  // o PNG guardado e a parte de cima da imagem original
constexpr float kSkyVScale = kSkyFullHeight / kSkyFileHeight;
const float kQualityDraw[3] = {0.55f, 0.8f, 1.0f};
const float kQualityDetail[3] = {0.0f, 1.0f, 1.0f};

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
    float h = dot(N, -uLightDir) * 0.5 + 0.5;
    // cel-shading: 3 tons com borda suave (sombra azul-violeta, tom base, luz quente)
    float s1 = smoothstep(0.40, 0.46, h);
    float s2 = smoothstep(0.68, 0.74, h);
    vec3 shade = mix(vec3(0.46, 0.55, 0.84), vec3(1.0), s1);
    shade = mix(shade, vec3(1.08, 1.04, 0.94), s2);
    vec3 amb = mix(vec3(0.90, 0.92, 0.88), vec3(1.0, 1.03, 1.08), N.y * 0.5 + 0.5);
    vec3 col = vColor * shade * amb;
    float luma = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(luma), col, 1.08);  // cores mais vivas (anime)
    vec3 V = normalize(uCamPos - vWorld);
    float rim = smoothstep(0.55, 0.75, 1.0 - max(dot(N, V), 0.0));
    col += rim * 0.10 * vec3(1.0, 0.96, 0.82) * s1;
    float fog = smoothstep(uFogStart, uFogEnd, length(vWorld - uCamPos));
    col = mix(col, uFogColor, fog);
    outColor = vec4(col, uAlpha);
}
)";

const char* kWaterVS = R"(#version 300 es
layout(location = 0) in vec3 aPos;
layout(location = 1) in float aDepth;
layout(location = 2) in float aSlope;
uniform mat4 uViewProj;
out vec3 vWorld;
out float vDepth;
out float vSlope;
void main() {
    vWorld = aPos;
    vSlope = aSlope;
    vDepth = aDepth;  // profundidade exata = -altura do terreno (a malha da agua usa a mesma grade do terreno na costa)
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
)";

// Agua "desenhada": faixas de cor por profundidade, linhas de onda, brilhos em estrela, espuma em aneis na costa.
const char* kWaterFS = R"(#version 300 es
precision highp float;
in vec3 vWorld;
in float vDepth;
in float vSlope;
uniform float uTime;
uniform vec3 uCamPos;
uniform vec3 uLightDir;
uniform vec3 uFogColor;
uniform sampler2D uSkyTex;
uniform float uHasTex;
uniform float uVScale;
uniform float uDetail;
out vec4 outColor;
const float PI = 3.14159265;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}
void main() {
    float d = vDepth;
    if (d < 0.0) discard;
    vec2 p = vWorld.xz;
    vec2 warp = vec2(vnoise(p * 0.07 + uTime * 0.05), vnoise(p * 0.07 + 11.0 - uTime * 0.04)) - 0.5;

    // faixas de cor por profundidade (aquarela): raso turquesa -> meio -> fundo azul
    float depthT = clamp(d / 7.0, 0.0, 1.0);
    float bands = depthT * 3.0 + warp.x * 0.5;
    float q = floor(bands);
    float tq = clamp((q + smoothstep(0.42, 0.58, fract(bands))) / 3.0, 0.0, 1.0);
    vec3 shallow = vec3(0.62, 0.96, 0.86), mid = vec3(0.16, 0.76, 0.86), deep = vec3(0.06, 0.40, 0.82);
    vec3 col = mix(mix(shallow, mid, smoothstep(0.0, 0.5, tq)), deep, smoothstep(0.5, 1.0, tq));

    // reflexo do ceu (so nas bordas de angulo rasante, em degraus suaves)
    vec3 V = normalize(uCamPos - vWorld);
    vec3 n = normalize(vec3(warp.x * 0.6, 1.0, warp.y * 0.6));
    float fres = pow(1.0 - max(dot(n, V), 0.0), 4.0);
    if (uHasTex > 0.5) {
        vec3 r = reflect(-V, n);
        vec2 suv = vec2(atan(r.z, r.x) / (2.0 * PI) + 0.5, min(acos(clamp(r.y, -1.0, 1.0)) / PI * uVScale, 1.0));
        col = mix(col, textureLod(uSkyTex, suv, 3.0).rgb, clamp(fres * 0.85, 0.0, 0.55));
    } else {
        col = mix(col, vec3(0.75, 0.9, 1.0), clamp(fres * 0.6, 0.0, 0.4));
    }

    // linhas de onda brancas e brilhos
    float ws = mix(0.34, 0.16, depthT);
    float wv = sin((p.x * 0.8 + p.y * 0.45) * ws * 3.0 + warp.x * 6.0 + uTime * 0.9)
             + sin((p.y * 0.9 - p.x * 0.3) * ws * 3.5 + warp.y * 6.0 - uTime * 0.7);
    float lines = smoothstep(1.55, 1.68, wv) * uDetail;
    col = mix(col, vec3(0.93, 1.0, 1.0), lines * 0.7);
    float spark = step(0.985, vnoise(p * 2.6 + vec2(uTime * 0.5, -uTime * 0.3))) * uDetail;
    vec3 H = normalize(-uLightDir + V);
    spark *= step(0.4, pow(max(dot(n, H), 0.0), 8.0));
    col += spark * 0.7;

    // espuma na costa, medida em METROS ate a linha d'agua (profundidade / inclinacao): largura constante em qualquer praia
    float sd = d / max(vSlope, 0.05);
    float wob = 0.12 * sin(uTime * 1.3 + p.x * 0.5 + p.y * 0.4) + 0.07 * sin(uTime * 2.1 - p.x * 0.9 + p.y * 0.7);
    float ring1 = 1.0 - smoothstep(0.40 + wob - 0.08, 0.40 + wob, sd);
    float gap = smoothstep(0.55, 0.60, vnoise(p * 0.9 + uTime * 0.2));
    float ring2 = smoothstep(1.15 + wob - 0.06, 1.15 + wob, sd) * (1.0 - smoothstep(1.55 + wob - 0.06, 1.55 + wob, sd)) * gap * uDetail;
    float foam = clamp(max(ring1, ring2), 0.0, 1.0);
    col = mix(col, vec3(1.0), foam);

    float alpha = mix(0.55, 0.95, smoothstep(0.0, 2.5, d));
    alpha = max(alpha, foam);
    float fog = smoothstep(130.0, 360.0, length(vWorld - uCamPos));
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

// Ceu: textura equiretangular (anime-day-cloudy). Abaixo do horizonte e perto dele mistura com a cor da nevoa
// (assim o mar/terreno distante some no ceu sem linha dura). Sem textura: ceu procedural de reserva.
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
uniform sampler2D uSkyTex;
uniform float uHasTex;
uniform float uVScale;
out vec4 outColor;
const float PI = 3.14159265;
void main() {
    vec3 dir = normalize(uFwd + uRight * (vNdc.x * uTan.x) + uUp * (vNdc.y * uTan.y));
    float e = dir.y;
    vec3 col;
    if (uHasTex > 0.5) {
        float u = atan(dir.z, dir.x) / (2.0 * PI) + 0.5;
        float v = min(acos(clamp(e, -1.0, 1.0)) / PI * uVScale, 1.0);
        // evita a linha na emenda do atan() escolhendo o gradiente continuo
        vec2 a = vec2(u, v), b = vec2(fract(u + 0.5), v);
        vec2 ax = dFdx(a), ay = dFdy(a), bx = dFdx(b), by = dFdy(b);
        bool useA = abs(ax.x) + abs(ay.x) <= abs(bx.x) + abs(by.x);
        col = textureGrad(uSkyTex, a, useA ? ax : bx, useA ? ay : by).rgb;
    } else {
        vec3 zenith = vec3(0.22, 0.50, 0.92);
        vec3 horizon = vec3(0.74, 0.88, 0.99);
        col = mix(horizon, zenith, smoothstep(0.0, 0.65, e));
    }
    col = mix(col, uFogColor, 1.0 - smoothstep(-0.02, 0.10, e));
    float s = max(dot(dir, uSunDir), 0.0);
    col += vec3(1.0, 0.92, 0.7) * (pow(s, 900.0) * 1.2 + pow(s, 28.0) * 0.10);
    outColor = vec4(col, 1.0);
}
)";

//                                              arvore palmeira pedra arbusto casa  grama flor  samambaia cogumelo tronco
constexpr float kDrawDist[kCategoryCount] = {290.0f, 290.0f, 210.0f, 150.0f, 450.0f, 80.0f, 75.0f, 90.0f, 70.0f, 160.0f};
constexpr bool kDoubleSided[kCategoryCount] = {true, true, false, true, false, true, true, true, false, false};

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
    waterSky_ = water_.uniform("uSkyTex"); waterHasTex_ = water_.uniform("uHasTex");
    waterVScale_ = water_.uniform("uVScale"); waterDetail_ = water_.uniform("uDetail");
    skyFwd_ = sky_.uniform("uFwd"); skyRight_ = sky_.uniform("uRight"); skyUp_ = sky_.uniform("uUp");
    skyTan_ = sky_.uniform("uTan"); skySun_ = sky_.uniform("uSunDir"); skyTime_ = sky_.uniform("uTime");
    skyFog_ = sky_.uniform("uFogColor");
    skyTex_u_ = sky_.uniform("uSkyTex"); skyHasTex_ = sky_.uniform("uHasTex"); skyVScale_ = sky_.uniform("uVScale");

    // ceu: textura anime. A cor da nevoa e tirada da faixa do horizonte da propria textura (sem emenda).
    if (skyTex_.load("sky_anime_day.png", 0.915f, 0.940f)) {
        fog_ = skyTex_.horizonColor;
    } else {
        LOGE("Ceu: textura nao carregou, usando ceu procedural");
    }

    // modelos
    for (int c = 0; c < kCategoryCount; ++c)
        for (int v = 0; v < kVariantCount[c]; ++v) models_[c][v].upload(models::buildModel(c, v));
    for (int v = 0; v < kVariantCount[kTree]; ++v) treeLod_[v].upload(models::buildModel(kTree, v, true));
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
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<void*>(4 * sizeof(float)));
    glBindVertexArray(0);

    glGenVertexArrays(1, &emptyVao_);
    LOGI("Renderer: %zu blocos de terreno, %zu lotes de objetos", chunks_.size(), batches_.size());
    return true;
}

void Renderer::shutdown() {
    for (auto& row : models_) for (Mesh& m : row) m.destroy();
    for (Mesh& m : treeLod_) m.destroy();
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
    world_.destroy(); water_.destroy(); sky_.destroy(); skyTex_.destroy();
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
    glUniform3f(skyFog_, fog_.x, fog_.y, fog_.z);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, skyTex_.id);
    glUniform1i(skyTex_u_, 0);
    glUniform1f(skyHasTex_, skyTex_.id ? 1.0f : 0.0f);
    glUniform1f(skyVScale_, kSkyVScale);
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
    glUniform3f(waterFog_, fog_.x, fog_.y, fog_.z);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, skyTex_.id);
    glUniform1i(waterSky_, 0);
    glUniform1f(waterHasTex_, skyTex_.id ? 1.0f : 0.0f);
    glUniform1f(waterVScale_, kSkyVScale);
    glUniform1f(waterDetail_, kQualityDetail[int(quality_)]);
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
    glClearColor(fog_.x, fog_.y, fog_.z, 1.0f);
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
    glUniform3f(wu_.fogColor, fog_.x, fog_.y, fog_.z);
    glUniform1f(wu_.fogStart, kFogStart);
    glUniform1f(wu_.fogEnd, kFogEnd);
    glUniform1f(wu_.alpha, 1.0f);

    setCull(true);
    for (const Chunk& c : chunks_) {
        // blocos totalmente dentro da nevoa nao precisam ser desenhados
        float dx = c.center.x - cam.pos.x, dz = c.center.z - cam.pos.z;
        if (std::sqrt(dx * dx + dz * dz) - c.radius > kFogEnd + 30.0f) continue;
        if (frustum.sphereVisible(c.center, c.radius)) c.mesh.draw(identity_);
    }

    for (const Batch& b : batches_) {
        float dx = b.center.x - cam.pos.x, dz = b.center.z - cam.pos.z;
        const float cellRadius = 50.0f;
        if (std::sqrt(dx * dx + dz * dz) - cellRadius > kDrawDist[b.category] * kQualityDraw[int(quality_)]) continue;
        if (!frustum.sphereVisible(b.center, cellRadius)) continue;
        setCull(!kDoubleSided[b.category]);
        if (b.category == kTree && std::sqrt(dx * dx + dz * dz) > kTreeLodDist + cellRadius) treeLod_[b.variant].draw(b.buf);
        else models_[b.category][b.variant].draw(b.buf);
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

void Renderer::rebuildTerrain(const World& world, float x0, float z0, float x1, float z1) {
    const float half = World::kSize * 0.5f, size = World::kSize / float(kTerrainChunks);
    auto idx = [&](float v) { return std::max(0, std::min(kTerrainChunks - 1, int(std::floor((v + half) / size)))); };
    for (int cj = idx(z0); cj <= idx(z1); ++cj) {
        for (int ci = idx(x0); ci <= idx(x1); ++ci) {
            TerrainChunkData d = buildTerrainChunk(world, ci, cj);
            Chunk& ch = chunks_[size_t(cj) * kTerrainChunks + ci];
            ch.mesh.upload(d.mesh);
            ch.center = d.center;
            ch.radius = d.radius;
        }
    }
}

void Renderer::rebuildWater() {
    if (!waterVao_) return;
    WaterData w = buildWater();
    waterIndexCount_ = GLsizei(w.indices.size());
    glBindVertexArray(waterVao_);
    glBindBuffer(GL_ARRAY_BUFFER, waterVbo_);
    glBufferData(GL_ARRAY_BUFFER, w.vertices.size() * sizeof(float), w.vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, waterIbo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, w.indices.size() * sizeof(uint32_t), w.indices.data(), GL_STATIC_DRAW);
    glBindVertexArray(0);
}

}  // namespace br
