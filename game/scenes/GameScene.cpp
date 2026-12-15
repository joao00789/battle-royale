#include "scenes/GameScene.h"
#include <algorithm>
#include <cmath>
#include "character/CharacterRenderer.h"
#include "core/Log.h"
#include "hud/Hud.h"

namespace br {

bool GameScene::init() {
    if (!worldReady_) {
        world_.generate(20261212u);
        player_.reset(world_.spawn());
        camera_.setYaw(world_.spawnYaw());  // comeca na area de demonstracao (lago + vegetacao + vila)
        match_.init(world_);
        worldReady_ = true;
        LOGI("Mundo gerado: %zu objetos, %zu vilas", world_.props().size(), world_.villages().size());
    }
    if (!renderer_.init(world_, Quality::Medium)) return false;
    if (!ui_.init()) return false;
    controls_.loadLayout();  // posicoes salvas dos botoes (pasta gravavel ja definida)
    buildMinimap();
    return true;
}

void GameScene::shutdown() {
    ui_.shutdown();
    renderer_.shutdown();
}

void GameScene::resize(int width, int height, float dp) {
    width_ = width; height_ = height; dp_ = dp;
    renderer_.resize(width, height);
    controls_.setScreen(width, height, dp);
}

void GameScene::buildMinimap() {
    const int N = 160;
    minimapSize_ = N;
    minimap_.assign(size_t(N) * N * 4, 255);
    const float half = World::kSize * 0.5f;
    for (int j = 0; j < N; ++j) {
        for (int i = 0; i < N; ++i) {
            float x = -half + (float(i) + 0.5f) / float(N) * World::kSize;
            float z = -half + (float(j) + 0.5f) / float(N) * World::kSize;
            float h = world_.terrainHeight(x, z);
            Vec3 c;
            if (h < 0.0f) c = lerp(Vec3(0.40f, 0.82f, 0.80f), Vec3(0.08f, 0.36f, 0.62f), smoothstepf(0.0f, 6.0f, -h));
            else c = world_.terrainColor(x, z, h, world_.slopeAt(x, z));
            uint8_t* px = &minimap_[(size_t(j) * N + i) * 4];
            px[0] = uint8_t(clampf(c.x, 0, 1) * 255.0f);
            px[1] = uint8_t(clampf(c.y, 0, 1) * 255.0f);
            px[2] = uint8_t(clampf(c.z, 0, 1) * 255.0f);
        }
    }
    for (const Placement& p : world_.props()) {
        if (p.category != kHouse) continue;
        int i = int((p.pos.x + half) / World::kSize * float(N)), j = int((p.pos.z + half) / World::kSize * float(N));
        for (int dj = -1; dj <= 1; ++dj)
            for (int di = -1; di <= 1; ++di) {
                int ii = i + di, jj = j + dj;
                if (ii < 0 || jj < 0 || ii >= N || jj >= N) continue;
                uint8_t* px = &minimap_[(size_t(jj) * N + ii) * 4];
                px[0] = 214; px[1] = 72; px[2] = 56;
            }
    }
    ui_.setMinimap(minimap_, N);
}

void GameScene::update(float dt) {
    time_ += dt;
    if (dt > 0.0f) fps_ += (1.0f / dt - fps_) * 0.05f;
    // qualidade adaptativa: se o FPS fica abaixo de 30 por 4 s seguidos, desce um nivel (nunca sobe sozinha)
    adaptTimer_ = fps_ < 30.0f ? adaptTimer_ + dt : 0.0f;
    adaptCooldown_ = std::max(0.0f, adaptCooldown_ - dt);
    if (adaptTimer_ > 4.0f && adaptCooldown_ <= 0.0f && renderer_.quality() != Quality::Low) {
        Quality q = renderer_.quality() == Quality::High ? Quality::Medium : Quality::Low;
        renderer_.setQuality(q);
        LOGI("FPS baixo (%.0f): qualidade reduzida para %d", fps_, int(q));
        match_.say(q == Quality::Low ? "Qualidade: Baixa (FPS baixo)" : "Qualidade: Média (FPS baixo)");
        adaptTimer_ = 0.0f; adaptCooldown_ = 12.0f; fps_ = 45.0f;
    }
    TouchState in = controls_.consume();
    const bool playing = match_.phase == Phase::Playing || match_.phase == Phase::Dead;
    const bool aimNow = playing && match_.currentWeapon() != kNoWeapon && (in.fire || match_.scoped);
    float wantDist = match_.phase == Phase::Plane ? 30.0f : (match_.phase == Phase::Freefall ? 8.5f : (match_.phase == Phase::Parachute ? 9.5f : (aimNow ? 1.7f : 2.3f)));
    float wantShoulder = playing ? (aimNow ? 0.62f : 0.50f) : 0.0f;
    float wantEye = !playing ? 1.4f : (player_.swimming() ? 1.3f : (match_.prone ? 0.55f : (match_.crouching ? 1.05f : 1.55f)));
    float kk = 1.0f - std::exp(-6.0f * dt);
    camDist_ += (wantDist - camDist_) * kk;
    shoulder_ += (wantShoulder - shoulder_) * kk;
    eye_ += (wantEye - eye_) * kk;
    fov_ += ((playing ? (aimNow ? 0.80f : 0.90f) : 1.0f) - fov_) * kk;
    camera_.setFov(fov_);
    camera_.setDistance(camDist_);
    camera_.setShoulder(shoulder_);
    camera_.setEyeHeight(eye_);
    Vec3 target = match_.phase == Phase::Plane ? match_.planePos : match_.playerPosition(player_);
    camera_.update(dt, world_, target, in.lookDX / dp_ * 0.0075f, in.lookDY / dp_ * 0.0055f);
    CameraParams cp = camera_.params();
    CharacterRenderer& ch = renderer_.character();
    Vec3 mm = ch.anim().muzzleModel();
    Vec3 muzzle = Vec3(0, 0, 0);
    {
        Mat4 cm = CharacterRenderer::modelMatrix(player_.pos, player_.yaw);
        muzzle = Vec3(cm.m[0] * mm.x + cm.m[4] * mm.y + cm.m[8] * mm.z + cm.m[12], cm.m[1] * mm.x + cm.m[5] * mm.y + cm.m[9] * mm.z + cm.m[13],
                      cm.m[2] * mm.x + cm.m[6] * mm.y + cm.m[10] * mm.z + cm.m[14]);
    }
    match_.update(dt, in, camera_.yaw(), cp.pos, cp.forward, muzzle, player_, world_);
    Animator& an = ch.anim();
    an.update(dt, match_.animInput(player_));
    if (match_.firedNow) an.fire();
    if (match_.reloadNow) an.reload();
    Hud::updateVisibility(controls_, match_);
}

void GameScene::render() {
    SceneExtras ex;
    ex.showPlayer = match_.phase != Phase::Plane;
    if (match_.phase == Phase::Plane) { ex.plane = true; ex.planePos = match_.planePos; ex.planeYaw = match_.planeYaw; ex.propAngle = match_.propAngle; }
    else if (match_.phase == Phase::Freefall || match_.phase == Phase::Parachute) {
        // o aviao continua seguindo a rota depois que o jogador pula
        ex.plane = true; ex.planePos = match_.planePos; ex.planeYaw = match_.planeYaw; ex.propAngle = match_.propAngle;
    }
    if (match_.phase == Phase::Parachute) { ex.canopy = match_.canopy; ex.canopyPos = match_.airPos; ex.canopyYaw = match_.airYaw; }
    static const Vec3 tints[kItemTypeCount] = {{0.95f, 0.60f, 0.25f}, {0.95f, 0.30f, 0.25f}, {0.90f, 0.45f, 0.80f}, {0.98f, 0.88f, 0.30f}, {0.35f, 0.90f, 0.45f}, {0.40f, 0.65f, 1.0f}};
    for (const LootItem& l : match_.loot) if (!l.taken) ex.loot.push_back({l.pos, tints[l.type]});
    for (const Tracer& t : match_.tracers) ex.tracers.push_back({t.a, t.b});
    const bool playing = match_.phase == Phase::Playing;
    Vec3 pos = match_.playerPosition(player_);
    CameraParams cp = camera_.params();
    renderer_.render(cp, pos, match_.playerYaw(player_), time_, playing && player_.swimming(), &ex);

    ui_.begin(width_, height_);
    // minimapa (canto superior esquerdo)
    const float R = 58.0f * dp_, cx = 14.0f * dp_ + R, cy = 14.0f * dp_ + R;
    ui_.disc(cx, cy, R + 3.0f * dp_, Color{0, 0, 0, 0.35f});
    ui_.minimap(cx, cy, R, 0.92f);
    ui_.disc(cx, cy, R, Color{1, 1, 1, 0.8f}, 0.03f);
    float mx = cx - R + (pos.x / World::kSize + 0.5f) * 2.0f * R;
    float my = cy - R + (pos.z / World::kSize + 0.5f) * 2.0f * R;
    float yaw = match_.playerYaw(player_);
    ui_.disc(mx, my, 5.0f * dp_, Color{1, 1, 1, 1});
    ui_.disc(mx, my, 5.0f * dp_, Color{0.9f, 0.2f, 0.15f, 1}, 0.45f);
    ui_.disc(mx + std::sin(yaw) * 9.0f * dp_, my + std::cos(yaw) * 9.0f * dp_, 2.6f * dp_, Color{1, 0.9f, 0.2f, 1});
    if (match_.phase != Phase::Playing) {  // rota do aviao no minimapa
        float px = cx - R + (match_.planePos.x / World::kSize + 0.5f) * 2.0f * R, pz = cy - R + (match_.planePos.z / World::kSize + 0.5f) * 2.0f * R;
        if (std::hypot(px - cx, pz - cy) < R) ui_.disc(px, pz, 4.0f * dp_, Color{1, 0.8f, 0.1f, 1});
    }
    float heading = std::atan2(cp.forward.x, -cp.forward.z);
    float alt = match_.phase == Phase::Plane ? match_.planePos.y : match_.altitudeAboveGround(world_);
    Hud::draw(ui_, controls_, match_, player_, pos, heading, fps_, alt);
    ui_.end();
}

}  // namespace br
