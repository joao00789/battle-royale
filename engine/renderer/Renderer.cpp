#include "renderer/Renderer.h"
#include <cmath>
#include <cstring>
#include "assets/BrmModels.h"
#include "assets/ProceduralModels.h"
#include "renderer/MeshBuilder.h"
#include "core/Log.h"
#include "shaders/Shaders.h"

namespace br {

namespace {
const Vec3 kLightDir = normalize(Vec3(-0.45f, -0.75f, -0.35f));

Instance makeInstance(const Mat4& m, const Vec3& tint = Vec3(1, 1, 1)) {
    Instance in;
    std::memcpy(in.m, m.m, sizeof(in.m));
    in.tint[0] = tint.x; in.tint[1] = tint.y; in.tint[2] = tint.z;
    in.pad = 0.0f;
    return in;
}

MeshData makeCrate() {
    Builder b;
    b.box(Vec3(-0.24f, 0.0f, -0.24f), Vec3(0.24f, 0.34f, 0.24f), Vec3(0.78f, 0.78f, 0.78f), Vec3(1.0f, 1.0f, 1.0f));
    b.box(Vec3(-0.26f, 0.30f, -0.26f), Vec3(0.26f, 0.38f, 0.26f), Vec3(0.62f, 0.62f, 0.62f), Vec3(0.95f, 0.95f, 0.95f));
    b.box(Vec3(-0.03f, 0.38f, -0.26f), Vec3(0.03f, 0.40f, 0.26f), Vec3(1, 1, 1), Vec3(1, 1, 1));
    return b.data;
}

MeshData makeBeam() {
    Builder b;
    b.box(Vec3(-0.5f, -0.5f, 0.0f), Vec3(0.5f, 0.5f, 1.0f), Vec3(1.0f, 0.93f, 0.55f), Vec3(1.0f, 0.97f, 0.7f));
    return b.data;
}

// paraquedas: cupula com gomos laranja/creme + cordas ate as maos do personagem (origem = pes do personagem)
MeshData makeCanopy() {
    Builder b;
    const int gores = 12, rings = 5;
    const float R = 3.4f, base = 5.4f, hgt = 1.9f;
    auto pt = [&](int g, int r) {
        float a = 6.2831853f * float(g) / float(gores);
        float t = float(r) / float(rings);                 // 0 = topo, 1 = borda
        float rr = R * std::sin(t * 1.25f) / std::sin(1.25f);
        float y = base + hgt * std::cos(t * 1.25f) - hgt * std::cos(1.25f);
        return Vec3(std::cos(a) * rr, y, std::sin(a) * rr);
    };
    for (int g = 0; g < gores; ++g) {
        Vec3 col = (g % 2 == 0) ? Vec3(0.98f, 0.52f, 0.14f) : Vec3(1.0f, 0.93f, 0.78f);
        for (int r = 0; r < rings; ++r) {
            Vec3 a = pt(g, r), c = pt(g, r + 1), d = pt(g + 1, r + 1), e = pt(g + 1, r);
            Vec3 n = normalize(Vec3((a.x + d.x) * 0.5f, 3.0f, (a.z + d.z) * 0.5f));
            uint32_t i0 = b.vertex(a, n, col), i1 = b.vertex(c, n, col), i2 = b.vertex(d, n, col), i3 = b.vertex(e, n, col);
            if (r == 0) { b.tri(i0, i1, i2); } else { b.tri(i0, i1, i2); b.tri(i0, i2, i3); }
        }
        // corda da borda ate as maos
        Vec3 rim = pt(g, rings), hand(g % 2 == 0 ? -0.28f : 0.28f, 1.9f, 0.0f);
        Vec3 w = normalize(cross(hand - rim, Vec3(0, 0, 1))) * 0.012f;
        if (length(w) < 1e-5f) w = Vec3(0.012f, 0, 0);
        b.flatQuad(rim - w, rim + w, hand + w, hand - w, Vec3(0.85f, 0.85f, 0.8f));
    }
    return b.data;
}
// parede da zona segura: cilindro aberto de raio 1 e altura 1 (escalado na instancia), azul translucido
MeshData makeZoneWall() {
    Builder b;
    const int seg = 72;
    for (int i = 0; i < seg; ++i) {
        float a0 = 6.2831853f * float(i) / float(seg), a1 = 6.2831853f * float(i + 1) / float(seg);
        Vec3 p0(std::cos(a0), 0, std::sin(a0)), p1(std::cos(a1), 0, std::sin(a1));
        Vec3 col = (i % 6 == 0) ? Vec3(0.55f, 0.85f, 1.0f) : Vec3(0.25f, 0.55f, 1.0f);
        uint32_t i0 = b.vertex(p0, p0, col), i1 = b.vertex(p1, p1, col);
        uint32_t i2 = b.vertex(p1 + Vec3(0, 1, 0), p1, col), i3 = b.vertex(p0 + Vec3(0, 1, 0), p0, col);
        b.tri(i0, i1, i2); b.tri(i0, i2, i3);
    }
    return b.data;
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
    for (int s = 0; s < kInitStages; ++s) if (!initStage(world, quality, s)) return false;
    return true;
}

bool Renderer::initStage(const World& world, Quality quality, int stage) {
    if (stage == 0) {
        world_ = &world;
        quality_ = quality;
        qs_ = qualityPreset(quality);
        if (!prop_.build(shaders::kPropVS, shaders::kPropFS)) return false;
        if (!terrainShader_.build(shaders::kTerrainVS, shaders::kTerrainFS)) return false;
        pu_ = locate(prop_);
        tu_ = locate(terrainShader_);
        return sky_.init(quality);
    }
    if (stage == 1) return terrain_.init(world);
    if (stage == 2) return vegetation_.init(world, quality);
    if (stage == 3) return water_.init(world, sky_.texture(), quality) && leaves_.init(world, qs_.leafParticles);
    if (!character_.init()) return false;
    lootMesh_.upload(makeCrate());
    beamMesh_.upload(makeBeam());
    canopyMesh_.upload(makeCanopy());
    zoneMesh_.upload(makeZoneWall());
    {
        std::vector<MeshData> parts;
        if (models::loadPlaneParts(parts) && parts.size() >= 5) {
            planeBody_.upload(parts[0]);
            for (int i = 0; i < 4; ++i) {
                MeshData& m = parts[size_t(i) + 1];
                Vec3 mn(1e9f, 1e9f, 1e9f), mx(-1e9f, -1e9f, -1e9f);
                for (const Vertex& v : m.vertices) { mn = Vec3(std::fmin(mn.x, v.px), std::fmin(mn.y, v.py), std::fmin(mn.z, v.pz)); mx = Vec3(std::fmax(mx.x, v.px), std::fmax(mx.y, v.py), std::fmax(mx.z, v.pz)); }
                propPivot_[i] = (mn + mx) * 0.5f;
                for (Vertex& v : m.vertices) { v.px -= propPivot_[i].x; v.py -= propPivot_[i].y; v.pz -= propPivot_[i].z; }
                planeProp_[i].upload(m);
            }
            planeOk_ = true;
        }
    }
    playerMesh_.upload(models::playerCapsule());
    shadowMesh_.upload(models::shadowDisc());
    return true;
}

void Renderer::setQuality(Quality q) {
    if (q == quality_) return;
    quality_ = q;
    qs_ = qualityPreset(q);
    vegetation_.setQuality(q);
    leaves_.setMax(qs_.leafParticles);
    water_.shutdown();
    water_.init(*world_, sky_.texture(), q);
}

void Renderer::shutdown() {
    water_.shutdown();
    leaves_.shutdown();
    character_.shutdown();
    vegetation_.shutdown();
    terrain_.shutdown();
    sky_.shutdown();
    playerMesh_.destroy(); shadowMesh_.destroy(); lootMesh_.destroy(); beamMesh_.destroy(); canopyMesh_.destroy(); planeBody_.destroy(); zoneMesh_.destroy();
    for (Mesh& m : planeProp_) m.destroy();
    for (InstanceBuffer& b : planeInst_) b.destroy();
    canopyInst_.destroy(); lootInst_.destroy(); beamInst_.destroy();
    playerInst_.destroy(); shadowInst_.destroy(); zoneInst_.destroy();
}

void Renderer::resize(int width, int height) {
    width_ = width > 0 ? width : 1;
    height_ = height > 0 ? height : 1;
    glViewport(0, 0, width_, height_);
}

void Renderer::beginLobbyFrame() {
    glViewport(0, 0, width_, height_);
    glClearColor(0.02f, 0.03f, 0.08f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Renderer::drawLobbyCharacter(const CameraParams& cam, float yaw) {
    if (!character_.loaded()) return;
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    Mat4 proj = Mat4::perspective(cam.fovY, float(width_) / float(height_), 0.1f, 80.0f);
    Mat4 cm = CharacterRenderer::modelMatrix(Vec3(0, 0, 0), yaw);
    character_.draw(character_.anim(), proj * cam.view, cm, kLightDir, cam.pos, Vec3(0.2f, 0.2f, 0.3f), 1.0e5f, 2.0e5f, Vec3(0.92f, 0.95f, 1.08f));
}

void Renderer::render(const CameraParams& camIn, const Vec3& playerPos, float playerYaw, float time, bool swimming, const SceneExtras* ex) {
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

    // folhas caindo
    float dt = lastTime_ < 0.0f ? 0.0f : time - lastTime_;
    lastTime_ = time;
    if (dt < 0.0f) dt = 0.0f;
    leaves_.update(dt, cam.pos);
    leaves_.draw(viewProj, cam, time, fog, qs_.fogEnd * 0.38f, qs_.fogEnd);
    prop_.use();

    // jogador
    glEnable(GL_CULL_FACE);
    const bool showPlayer = !ex || ex->showPlayer;
    if (showPlayer) {
        if (character_.loaded()) {
            Mat4 cm = CharacterRenderer::modelMatrix(playerPos, playerYaw);
            character_.draw(viewProj, cm, kLightDir, cam.pos, fog, qs_.fogEnd * 0.38f, qs_.fogEnd);
            prop_.use();
            character_.drawWeapon(cm, playerInst_);
        } else {
            playerInst_.uploadOne(makeInstance(Mat4::trs(playerPos, playerYaw, 1.0f)));
            playerMesh_.draw(playerInst_);
        }
    }
    if (ex && character_.loaded()) {
        for (const SceneExtras::Bot& b : ex->bots) {
            float dx = b.pos.x - cam.pos.x, dz = b.pos.z - cam.pos.z;
            if (dx * dx + dz * dz > 170.0f * 170.0f) continue;
            Mat4 cm = CharacterRenderer::modelMatrix(b.pos, b.yaw);
            character_.draw(*b.anim, viewProj, cm, kLightDir, cam.pos, fog, qs_.fogEnd * 0.38f, qs_.fogEnd, b.tint);
            prop_.use();
            character_.drawWeapon(*b.anim, cm, playerInst_);
        }
    }
    if (ex) {
        prop_.use();
        glDisable(GL_CULL_FACE);
        if (ex->plane && planeOk_) {
            Mat4 pm = Mat4::trs(ex->planePos, ex->planeYaw - 1.5707963f, 1.0f);
            planeInst_[0].uploadOne(makeInstance(pm));
            planeBody_.draw(planeInst_[0]);
            for (int i = 0; i < 4; ++i) {
                float ang = ex->propAngle * (i % 2 == 0 ? 1.0f : -1.0f);
                planeInst_[i + 1].uploadOne(makeInstance(pm * Mat4::translate(propPivot_[i]) * Mat4::rotateX(ang)));
                planeProp_[i].draw(planeInst_[i + 1]);
            }
        }
        if (ex->canopy > 0.01f) {
            float k = 0.25f + 0.75f * ex->canopy;
            Mat4 cm = Mat4::trs(ex->canopyPos, ex->canopyYaw, 1.0f);
            for (int i = 0; i < 3; ++i) { cm.m[i] *= k; cm.m[8 + i] *= k; }  // abre em largura (colunas X e Z)
            canopyInst_.uploadOne(makeInstance(cm));
            canopyMesh_.draw(canopyInst_);
        }
        if (!ex->loot.empty()) {
            std::vector<Instance> v;
            for (const SceneExtras::Loot& l : ex->loot) {
                float dx = l.pos.x - cam.pos.x, dz = l.pos.z - cam.pos.z;
                if (dx * dx + dz * dz > 110.0f * 110.0f) continue;
                float bob = std::sin(time * 2.0f + l.pos.x * 0.7f) * 0.05f;
                v.push_back(makeInstance(Mat4::trs(l.pos + Vec3(0, 0.12f + bob, 0), time * 0.9f + l.pos.z, 1.0f), l.tint));
            }
            if (!v.empty()) { lootInst_.upload(v); lootMesh_.draw(lootInst_); }
        }
        if (!ex->tracers.empty()) {
            std::vector<Instance> v;
            for (const SceneExtras::Beam& t : ex->tracers) {
                Vec3 d = t.b - t.a; float len = length(d);
                if (len < 0.05f) continue;
                Vec3 z = d * (1.0f / len), x = normalize(cross(Vec3(0, 1, 0), z)), y = cross(z, x);
                Mat4 m = Mat4::identity();
                m.m[0] = x.x * 0.035f; m.m[1] = x.y * 0.035f; m.m[2] = x.z * 0.035f;
                m.m[4] = y.x * 0.035f; m.m[5] = y.y * 0.035f; m.m[6] = y.z * 0.035f;
                m.m[8] = z.x * len; m.m[9] = z.y * len; m.m[10] = z.z * len;
                m.m[12] = t.a.x; m.m[13] = t.a.y; m.m[14] = t.a.z;
                v.push_back(makeInstance(m, Vec3(1.6f, 1.5f, 1.0f)));
            }
            if (!v.empty()) { beamInst_.upload(v); beamMesh_.draw(beamInst_); }
        }
        glEnable(GL_CULL_FACE);
    }

    // agua (mistura alfa, depois dos opacos)
    water_.draw(viewProj, cam, time, kLightDir, fog, qs_.fogEnd * 0.38f, qs_.fogEnd);

    // sombra circular sob o jogador (nao quando nada: o chao esta no fundo da agua)
    const bool playerShadow = !(swimming || !showPlayer || (ex && ex->canopy > 0.0f));
    if (!playerShadow && (!ex || (ex->bots.empty() && !ex->zone))) return;
    prop_.use();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    if (ex && ex->zone && ex->zoneR > 1.0f) {
        glUniform1f(pu_.alpha, 0.20f + 0.05f * std::sin(time * 2.2f));
        Mat4 zm = Mat4::identity();
        zm.m[0] = ex->zoneR; zm.m[5] = 160.0f; zm.m[10] = ex->zoneR;
        zm.m[12] = ex->zoneX; zm.m[13] = -10.0f; zm.m[14] = ex->zoneZ;
        zoneInst_.uploadOne(makeInstance(zm));
        zoneMesh_.draw(zoneInst_);
    }
    glUniform1f(pu_.alpha, 0.32f);
    if (playerShadow) {
        float gy = world_->groundHeight(playerPos.x, playerPos.z, playerPos.y);
        shadowInst_.uploadOne(makeInstance(Mat4::translate(Vec3(playerPos.x, gy + 0.08f, playerPos.z))));
        shadowMesh_.draw(shadowInst_);
    }
    if (ex) for (const SceneExtras::Bot& b : ex->bots) {
        float gy = world_->groundHeight(b.pos.x, b.pos.z, b.pos.y);
        shadowInst_.uploadOne(makeInstance(Mat4::translate(Vec3(b.pos.x, gy + 0.08f, b.pos.z))));
        shadowMesh_.draw(shadowInst_);
    }
    glUniform1f(pu_.alpha, 1.0f);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
}

}  // namespace br
