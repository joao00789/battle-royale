#include "gameplay/Match.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace br {

const WeaponDef kWeaponDefs[kWeaponCount] = {
    {"Pistola", 12, 24.0f, 4.5f, 0.010f, 120.0f, 1.8f},
    {"Fuzil", 30, 28.0f, 9.0f, 0.016f, 220.0f, 2.0f},
    {"Submetralhadora", 25, 19.0f, 13.0f, 0.030f, 150.0f, 1.8f},
    {"AWM", 5, 95.0f, 0.9f, 0.0015f, 420.0f, 2.5f},   // sniper: 2 tiros no corpo, 1 na cabeca
};
const float kScopeMag[kScopeCount] = {1.0f, 1.35f, 2.0f, 4.0f, 8.0f};
const char* const kScopeNames[kScopeCount] = {"Sem mira", "Ponto vermelho", "Mira 2x", "Mira 4x", "AWM"};
const char* const kItemNames[kItemTypeCount] = {"Pistola", "Fuzil", "Submetralhadora", "AWM", "Munição", "Kit médico", "Colete"};

namespace {
constexpr float kPlaneAlt = 150.0f, kPlaneSpeed = 42.0f;
constexpr float kChuteAlt = 80.0f;   // abre sozinho abaixo disso
uint32_t hash32(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
}  // namespace

namespace {
// segmento o + d*t (0..tmax) contra caixa orientada (paredes, finas): teste de "slabs" no espaco local da caixa
bool segBox(const Vec3& o, const Vec3& d, float tmax, const BoxCollider& b, float& tHit) {
    float dx = o.x - b.x, dz = o.z - b.z;
    float c = std::cos(b.yaw), s = std::sin(b.yaw);
    float ox = c * dx - s * dz, oz = s * dx + c * dz, vx = c * d.x - s * d.z, vz = s * d.x + c * d.z;
    float t0 = 0.0f, t1 = tmax;
    auto slab = [&](float po, float pv, float lo, float hi) {
        if (std::fabs(pv) < 1e-7f) return po >= lo && po <= hi;
        float a = (lo - po) / pv, b2 = (hi - po) / pv;
        if (a > b2) std::swap(a, b2);
        t0 = std::max(t0, a); t1 = std::min(t1, b2);
        return t0 <= t1;
    };
    if (!slab(ox, vx, -b.hx, b.hx) || !slab(oz, vz, -b.hz, b.hz) || !slab(o.y, d.y, b.y0, b.y1)) return false;
    tHit = t0;
    return true;
}
// segmento contra cilindro vertical (arvores, pedras)
bool segCircle(const Vec3& o, const Vec3& d, float tmax, const CircleCollider& c, float& tHit) {
    float fx = o.x - c.x, fz = o.z - c.z;
    float a = d.x * d.x + d.z * d.z;
    float t0, t1;
    if (a < 1e-9f) { if (fx * fx + fz * fz > c.r * c.r) return false; t0 = 0.0f; t1 = tmax; }
    else {
        float bq = fx * d.x + fz * d.z, cq = fx * fx + fz * fz - c.r * c.r, disc = bq * bq - a * cq;
        if (disc < 0.0f) return false;
        float sq = std::sqrt(disc);
        t0 = (-bq - sq) / a; t1 = (-bq + sq) / a;
        t0 = std::max(t0, 0.0f); t1 = std::min(t1, tmax);
        if (t0 > t1) return false;
    }
    if (std::fabs(d.y) > 1e-7f) {
        float ya = (c.y0 - o.y) / d.y, yb = (c.y1 - o.y) / d.y;
        if (ya > yb) std::swap(ya, yb);
        t0 = std::max(t0, ya); t1 = std::min(t1, yb);
        if (t0 > t1) return false;
    } else if (o.y < c.y0 || o.y > c.y1) return false;
    tHit = t0;
    return true;
}
}  // namespace

// Raio contra o mundo. O terreno e amostrado a cada 0,4 m, mas paredes e troncos sao testados de forma exata em cada trecho
// (paredes de casa sao mais finas que o passo, entao a amostragem simples deixava a bala atravessar).
bool raycastWorld(const World& w, const Vec3& o, const Vec3& d, float maxDist, Vec3& hit) {
    const float step = 0.4f;
    for (float t = 0.0f; t < maxDist; t += step) {
        const float seg = std::min(step, maxDist - t);
        const Vec3 p0 = o + d * t, p1 = o + d * (t + seg), mid = (p0 + p1) * 0.5f;
        float best = 1e9f, th;
        if (seg > 0.0f && p1.y < w.terrainHeight(p1.x, p1.z)) best = seg;   // entrou no terreno neste trecho
        for (int ci : w.nearCircles(mid.x, mid.z)) { if (segCircle(p0, d, seg, w.circles()[size_t(ci)], th)) best = std::min(best, th); }
        for (int bi : w.nearBoxes(mid.x, mid.z)) { if (segBox(p0, d, seg, w.boxes()[size_t(bi)], th)) best = std::min(best, th); }
        if (best < 1e8f) { hit = p0 + d * best; return true; }
    }
    hit = o + d * maxDist;
    return false;
}

void Match::init(const World& world, bool testLoadout) {
    sprinting = false; sprintAuto_ = false; assistLock_ = -1; hasMarker = false;
    loot.clear();
    const std::vector<LootSpot>& spots = world.lootSpots();
    for (size_t i = 0; i < spots.size(); ++i) {
        float r = float(hash32(uint32_t(i) * 7919u + 13u) & 0xFFFF) / 65535.0f;
        int type = r < 0.04f ? kItemAwm : r < 0.14f ? kItemRifle : r < 0.26f ? kItemSmg : r < 0.36f ? kItemPistol : r < 0.64f ? kItemAmmo : r < 0.84f ? kItemMedkit : kItemArmor;
        loot.push_back({spots[i].pos, type, false});
    }
    Vec3 dc = world.demoCenter();
    float half = World::kSize * 0.5f + 160.0f;
    planeStart_ = Vec3(-half, kPlaneAlt, dc.z);
    planeEnd_ = Vec3(half, kPlaneAlt, dc.z);
    planePos = planeStart_;
    planeYaw = 1.5707963f;  // frente do aviao = +x
    phase = Phase::Plane;
    planeT_ = 0.0f;
    health = 100; armor = 0; medkits = 1; kills = 0; alive = 1;
    if (testLoadout) { weapon[0] = kRifle; weapon[1] = kAwm; mag[0] = 30; mag[1] = 5; current = 0; reserve = 150; }
    else { weapon[0] = kPistol; weapon[1] = kNoWeapon; mag[0] = 12; mag[1] = 0; current = 0; reserve = 36; }
    crouching = scoped = prone = false; stance = stanceGoal_ = 0; scopeSel = 0; reloadT_ = -1.0f; feed.clear(); tracers.clear();
    headshots = 0; crosshairRed = false;
    online = false; respawnDelay = 1.2f; botsEnabled = true; netHits.clear();
    zone = Zone{}; zoneEnabled = true; respawnAllowed = true; matchOver = false; placement = 0; matchTime = 0.0f;
    bots.clear(); pops.clear(); hitMarker = hitMarkerHead = 0.0f; hitKill = false; hurtT = 0.0f; assistYaw = assistPitch = 0.0f; fireHeldT_ = deadT_ = 0.0f;
}

void Match::initWithLoadout(const World& world, int w0, int w1, int botCountIn) {
    init(world, false);
    weapon[0] = w0; weapon[1] = w1;
    mag[0] = w0 == kNoWeapon ? 0 : kWeaponDefs[w0].mag; mag[1] = w1 == kNoWeapon ? 0 : kWeaponDefs[w1].mag;
    current = w0 != kNoWeapon ? 0 : 1;
    reserve = 150;
    botCount = botCountIn;
    botRespawn = botCountIn != 9;          // BR ranqueado (9 bots): quem morre nao volta, colocacao vale
    respawnAllowed = botCountIn != 9;
}

float Match::planeProgress() const { return clampf(planeT_ * kPlaneSpeed / length(planeEnd_ - planeStart_), 0.0f, 1.0f); }

float Match::altitudeAboveGround(const World& w) const { return airPos.y - w.terrainHeight(airPos.x, airPos.z); }

void Match::takeDamage(float d, int attacker) {
    if (phase == Phase::Dead) return;
    float absorbed = std::min(armor, d * 0.5f);
    armor -= absorbed;
    health -= d - absorbed;
    damageFlash = 1.0f;
    if (health <= 0.0f) {
        health = 0.0f; phase = Phase::Dead; deadT_ = 0.0f; scoped = false;
        placement = botsAlive() + 1;
        if (!respawnAllowed) matchOver = true;
        say(attacker >= 0 ? "Bot " + std::to_string(attacker + 1) + " eliminou você" : std::string("Você foi eliminado"));
    }
}

void Match::beginOnline(const World& world, int w0, int w1, Player& player, uint32_t seed, bool csMode) {
    initWithLoadout(world, w0, w1, 0);
    online = true; botsEnabled = false; respawnDelay = 3.4f;
    zoneEnabled = !csMode;                 // BR online tem zona (servidor manda); CS e mata-mata sem zona
    respawnAllowed = csMode;               // BR online: morreu, acabou (colocacao); CS renasce
    if (zoneEnabled) startZone(world);     // ate o servidor mandar a zona oficial, mostra a local
    rng_ ^= seed * 2654435761u + 12345u;
    bots.clear();
    respawnPlayer(player, world);   // nasce direto no chao, num ponto livre sorteado (sem aviao)
    feed.clear();
    say("Partida online: boa sorte!");
}

Bot* Match::remoteBot(int netId, bool create) {
    for (Bot& b : bots) if (b.remote && b.netId == netId && !b.gone) return &b;
    if (!create) return nullptr;
    for (Bot& b : bots) if (b.remote && b.gone) { Bot nb; nb.remote = true; nb.netId = netId; nb.id = netId; b = nb; return &b; }   // reaproveita vaga
    Bot nb; nb.remote = true; nb.netId = netId; nb.id = netId; nb.weapon = kRifle;
    bots.push_back(nb);
    return &bots.back();
}

void Match::applyServerDamage(float newHealth, const std::string& attackerName) {
    if (phase == Phase::Dead) return;
    health = newHealth; damageFlash = 1.0f;
    if (health <= 0.0f) { health = 0.0f; phase = Phase::Dead; deadT_ = 0.0f; scoped = false; placement = botsAlive() + 1; if (!respawnAllowed) matchOver = true; say(attackerName + " eliminou você"); }
}

void Match::leavePlane(const Vec3& camForward) {
    phase = Phase::Freefall;
    airPos = planePos + Vec3(0, -3.0f, 0);
    Vec3 f(planeEnd_.x - planeStart_.x, 0, planeEnd_.z - planeStart_.z);
    airVel = normalize(f) * 22.0f;
    airYaw = std::atan2(airVel.x, airVel.z);
    freefallT_ = 0.0f;
    (void)camForward;
    say("Queda livre! Toque em PULAR para abrir o paraquedas");
}

AnimInput Match::animInput(const Player& p) const {
    AnimInput a;
    a.armed = currentWeapon() != kNoWeapon;
    switch (phase) {
        case Phase::Plane: a.inPlane = true; break;
        case Phase::Freefall: a.freefall = true; a.grounded = false; break;
        case Phase::Parachute: a.parachute = true; a.grounded = false; break;
        case Phase::Dead: a.dead = true; break;
        default:
            a.speed = speed_ * 0.55f;  // velocidade da animacao (andar ~2,6 / correr ~4,5)
            a.vy = vy_;
            a.grounded = grounded_;
            a.swimming = swimming_;
            a.crouching = crouching;
            a.prone = prone;
            a.aiming = aimTimer_ > 0.0f || scoped;
            break;
    }
    (void)p;
    return a;
}

void Match::update(float dt, const TouchState& in, float camYaw, const Vec3& camPos, const Vec3& camForward, const Vec3& muzzle, Player& player, const World& world) {
    if (dt > 0.1f) dt = 0.1f;
    firedNow = reloadNow = false;
    damageFlash = std::max(0.0f, damageFlash - dt * 2.5f);
    hitMarker = std::max(0.0f, hitMarker - dt * 5.0f);
    for (Tracer& t : tracers) t.life -= dt;
    tracers.erase(std::remove_if(tracers.begin(), tracers.end(), [](const Tracer& t) { return t.life <= 0.0f; }), tracers.end());
    for (FeedLine& f : feed) f.life -= dt;
    feed.erase(std::remove_if(feed.begin(), feed.end(), [](const FeedLine& f) { return f.life <= 0.0f; }), feed.end());
    propAngle += dt * 38.0f;
    hitMarkerHead = std::max(0.0f, hitMarkerHead - dt * 5.0f);
    hurtT = std::max(0.0f, hurtT - dt);
    for (DamagePop& p : pops) p.life -= dt;
    pops.erase(std::remove_if(pops.begin(), pops.end(), [](const DamagePop& p) { return p.life <= 0.0f; }), pops.end());
    assistYaw = assistPitch = 0.0f; assistActive = false;

    switch (phase) {
        case Phase::Plane: {
            planeT_ += dt;
            Vec3 dir = normalize(planeEnd_ - planeStart_);
            planePos = planeStart_ + dir * (planeT_ * kPlaneSpeed);
            airPos = planePos;
            if (in.jump && planeProgress() > 0.04f) leavePlane(camForward);
            else if (planeProgress() >= 0.97f) leavePlane(camForward);
            break;
        }
        case Phase::Freefall: {
            freefallT_ += dt;
            Vec3 fwd(-std::sin(camYaw), 0, -std::cos(camYaw)), right(std::cos(camYaw), 0, -std::sin(camYaw));
            Vec3 want = fwd * (10.0f + 16.0f * std::max(0.0f, in.moveY)) + right * (in.moveX * 14.0f) - fwd * (std::min(0.0f, in.moveY) * -7.0f);
            if (std::fabs(in.moveX) + std::fabs(in.moveY) < 0.1f) want = fwd * 9.0f;
            float k = 1.0f - std::exp(-1.6f * dt);
            airVel.x += (want.x - airVel.x) * k; airVel.z += (want.z - airVel.z) * k;
            airVel.y = std::max(airVel.y - 28.0f * dt, -52.0f);
            airPos += airVel * dt;
            if (std::hypot(airVel.x, airVel.z) > 2.0f) airYaw += wrapAngle(std::atan2(airVel.x, airVel.z) - airYaw) * (1.0f - std::exp(-5.0f * dt));
            float alt = altitudeAboveGround(world);
            if ((in.jump && freefallT_ > 0.8f) || alt < kChuteAlt) { phase = Phase::Parachute; canopy = 0.0f; if (alt < kChuteAlt) say("Paraquedas aberto automaticamente"); }
            break;
        }
        case Phase::Parachute: {
            canopy = std::min(1.0f, canopy + dt * 2.2f);
            Vec3 fwd(-std::sin(camYaw), 0, -std::cos(camYaw)), right(std::cos(camYaw), 0, -std::sin(camYaw));
            Vec3 want = fwd * (4.0f + 8.0f * std::max(0.0f, in.moveY)) + right * (in.moveX * 7.0f);
            float k = 1.0f - std::exp(-1.8f * dt);
            airVel.x += (want.x - airVel.x) * k; airVel.z += (want.z - airVel.z) * k;
            airVel.y += (-7.0f - airVel.y) * (1.0f - std::exp(-2.0f * dt));
            airPos += airVel * dt;
            if (std::hypot(airVel.x, airVel.z) > 1.5f) airYaw += wrapAngle(std::atan2(airVel.x, airVel.z) - airYaw) * (1.0f - std::exp(-4.0f * dt));
            const float lim = World::kSize * 0.5f - 12.0f;
            airPos.x = clampf(airPos.x, -lim, lim); airPos.z = clampf(airPos.z, -lim, lim);
            float gh = std::max(world.groundHeight(airPos.x, airPos.z, airPos.y), 0.0f);
            if (airPos.y <= gh + 0.05f) {
                Vec3 land(airPos.x, std::max(world.groundHeight(airPos.x, airPos.z, airPos.y), airPos.y - 0.0f), airPos.z);
                land.y = world.groundHeight(airPos.x, airPos.z, airPos.y);
                player.reset(land);
                player.yaw = airYaw;
                phase = Phase::Playing;
                lastPos_ = land;
                if (botsEnabled) spawnBots(land, world, botCount);
                if (zoneEnabled && !zone.active) startZone(world);
                say("Pouso! Procure armas e itens nas casas");
            }
            break;
        }
        case Phase::Playing:
            playing(dt, in, camYaw, camPos, camForward, muzzle, player, world);
            break;
        case Phase::Dead:
            deadT_ += dt;
            if (respawnAllowed && in.jump && deadT_ > respawnDelay) respawnPlayer(player, world);
            break;
    }
    if (phase == Phase::Playing || phase == Phase::Dead) {
        matchTime += dt;
        updateZone(dt, player, world);
        updateBots(dt, player, world);
        alive = (phase == Phase::Dead ? 0 : 1) + botsAlive();
        if (!matchOver && phase == Phase::Playing && !botRespawn && botsEnabled && botsAlive() == 0 && !bots.empty()) {
            matchOver = true; placement = 1;
            say("VITÓRIA! Você foi o último sobrevivente");
        }
    }
}

void Match::playing(float dt, const TouchState& in, float camYaw, const Vec3& camPos, const Vec3& camForward, const Vec3& muzzle, Player& player, const World& world) {
    if (in.crouch) stanceGoal_ = stance == 1 ? 0 : 1;
    if (in.prone) stanceGoal_ = stance == 2 ? 0 : 2;
    bool jumpPressed = in.jump;
    if (stance > 0 && jumpPressed) { stanceGoal_ = 0; jumpPressed = false; }   // pular de agachado/deitado: levanta primeiro
    stanceTimer_ -= dt;
    if (stance != stanceGoal_ && stanceTimer_ <= 0.0f) { stance += stanceGoal_ > stance ? 1 : -1; stanceTimer_ = 0.30f; }
    crouching = stance == 1; prone = stance == 2;
    if (in.scope) scoped = !scoped;
    if (in.scopeSel) {
        if (currentWeapon() == kAwm) say("A AWM usa a própria luneta (8x)");
        else { scopeSel = (scopeSel + 1) % 3; static const char* nm[3] = {"Ponto vermelho", "Mira 2x", "Mira 4x"}; say(std::string("Mira: ") + nm[scopeSel]); }
    }
    // a arma mira para onde a camera olha enquanto atira/mira
    bool aiming = (in.fire && currentWeapon() != kNoWeapon) || scoped;
    if (aiming) aimTimer_ = 2.5f; else aimTimer_ = std::max(0.0f, aimTimer_ - dt);
    player.speedScale = prone ? 0.25f : crouching ? 0.55f : (aimTimer_ > 0.0f && currentWeapon() != kNoWeapon ? 0.8f : 1.0f);
    float mag01 = std::min(1.0f, std::hypot(in.moveX, in.moveY));
    // CORRER: o botao liga a corrida. Sem analogico = corre sozinho para frente (ate mexer no analogico); com o analogico ja
    // segurado = corre na direcao dele (soltar o analogico para). Agachar, deitar, atirar ou nadar cancelam; PULAR nao cancela (salta para frente e continua correndo).
    if (in.sprint) {
        sprinting = !sprinting && stance == 0 && !player.swimming();
        sprintAuto_ = mag01 < 0.1f;
    }
    if (sprinting && (in.crouch || in.prone || in.fire || stance != 0 || player.swimming() || (sprintAuto_ ? mag01 > 0.1f : mag01 < 0.1f))) sprinting = false;
    float mvX = in.moveX, mvY = in.moveY;
    if (sprinting) {
        if (sprintAuto_) { mvX = 0.0f; mvY = 1.0f; }
        else if (mag01 > 0.01f) { mvX /= mag01; mvY /= mag01; }
    }
    bool run = sprinting;
    Vec3 before = player.pos;
    player.update(dt, mvX, mvY, camYaw, (jumpPressed || (in.jumpHeld && stance == 0)), run, world);
    if (aimTimer_ > 0.0f && currentWeapon() != kNoWeapon && !player.swimming()) {
        float target = std::atan2(-std::sin(camYaw), -std::cos(camYaw));
        player.yaw += wrapAngle(target - player.yaw) * (1.0f - std::exp(-16.0f * dt));
    }
    speed_ = std::hypot(player.pos.x - before.x, player.pos.z - before.z) / std::max(dt, 1e-4f);
    vy_ = player.verticalSpeed();
    grounded_ = player.grounded();
    swimming_ = player.swimming();
    if (swimming_) { stance = stanceGoal_ = 0; crouching = prone = false; }

    // troca de arma / curar
    if (in.slot >= 0 && in.slot < 2 && weapon[in.slot] != kNoWeapon && in.slot != current) { current = in.slot; reloadT_ = -1.0f; }
    if (in.heal && medkits > 0 && health < 100.0f) { medkits--; health = std::min(100.0f, health + 50.0f); say("Kit médico usado (+50)"); }

    // itens no chao
    nearLoot = -1;
    float bd = 2.4f;
    for (size_t i = 0; i < loot.size(); ++i) {
        if (loot[i].taken) continue;
        float d = std::hypot(loot[i].pos.x - player.pos.x, loot[i].pos.z - player.pos.z);
        if (d < bd && std::fabs(loot[i].pos.y - player.pos.y) < 2.6f) { bd = d; nearLoot = int(i); }
    }
    if (in.pickup && nearLoot >= 0) {
        LootItem& it = loot[size_t(nearLoot)];
        bool ok = true;
        switch (it.type) {
            case kItemPistol: case kItemRifle: case kItemSmg: {
                int id = it.type;  // ItemType -> WeaponId (mesma ordem)
                int slot = weapon[0] == kNoWeapon ? 0 : (weapon[1] == kNoWeapon ? 1 : current);
                weapon[slot] = id; mag[slot] = kWeaponDefs[id].mag; current = slot; reloadT_ = -1.0f;
                reserve = std::min(reserve + kWeaponDefs[id].mag, 240);
                break;
            }
            case kItemAmmo: reserve = std::min(reserve + 30, 240); break;
            case kItemMedkit: if (medkits < 5) medkits++; else ok = false; break;
            case kItemArmor: if (armor < 100.0f) armor = std::min(100.0f, armor + 50.0f); else ok = false; break;
        }
        if (ok) { it.taken = true; say(std::string("Pegou: ") + kItemNames[it.type]); }
        else say("Não cabe mais");
        nearLoot = -1;
    }

    // recarga e tiro
    int w = currentWeapon();
    fireHeldT_ = in.fire ? fireHeldT_ + dt : 0.0f;
    cooldown_ = std::max(0.0f, cooldown_ - dt);
    if (reloadT_ >= 0.0f) {
        reloadT_ += dt;
        if (reloadT_ >= Animator::kReloadTime) {
            int need = kWeaponDefs[w].mag - mag[current], take = std::min(need, reserve);
            mag[current] += take; reserve -= take; reloadT_ = -1.0f;
        }
    }
    crosshairRed = false;
    if (w != kNoWeapon && !player.swimming()) { int ti; float ta; Vec3 td; crosshairRed = findAssistTarget(camPos, camForward, world, ti, ta, td); }
    Vec3 assistDir = camForward; bool assisted = false;
    if (!in.fire || w == kNoWeapon || reloadT_ >= 0.0f || mag[current] <= 0 || assistLock_ >= int(bots.size())) assistLock_ = -1;
    if (assistLock_ >= 0) crosshairRed = true;
    if (in.fire && w != kNoWeapon && (crosshairRed || assistLock_ >= 0) && !player.swimming() && reloadT_ < 0.0f && mag[current] > 0)
        assisted = computeAssist(dt, camPos, camForward, assistDir, world);
    if (w != kNoWeapon) {
        bool wantReload = in.reload || (mag[current] == 0 && in.fire);
        if (wantReload && reloadT_ < 0.0f && mag[current] < kWeaponDefs[w].mag && reserve > 0 && !player.swimming()) { reloadT_ = 0.0f; reloadNow = true; }
        if (in.fire && reloadT_ < 0.0f && cooldown_ <= 0.0f && mag[current] > 0 && !player.swimming()) {
            const WeaponDef& wd = kWeaponDefs[w];
            cooldown_ = 1.0f / wd.rate;
            mag[current]--;
            Vec3 dir = camForward;
            if (assisted) dir = assistDir;
            float spreadMul = scoped ? 0.35f : (w == kAwm ? 8.0f : 1.0f);   // sniper sem luneta e bem imprecisa
            dir = normalize(dir + Vec3(rnd() - 0.5f, rnd() - 0.5f, rnd() - 0.5f) * (wd.spread * 2.0f * spreadMul));
            float toPlayer = length(player.pos + Vec3(0, 1.2f, 0) - camPos);
            Vec3 origin = camPos + dir * (toPlayer + 0.6f);
            Vec3 hit, headPos = player.pos + Vec3(0, prone ? 0.35f : (crouching ? 1.0f : 1.5f), 0);
            float wallDist;
            Vec3 toO = origin - headPos; float toOLen = length(toO);
            if (toOLen > 0.05f && raycastWorld(world, headPos, toO * (1.0f / toOLen), toOLen, hit)) {
                wallDist = 0.0f;   // parede entre a cabeca e o ponto de saida: o tiro bate nela (nao atravessa)
                origin = headPos;
            } else {
                raycastWorld(world, origin, dir, wd.range, hit);
                wallDist = length(hit - origin);
            }
            Vec3 botHit;
            if (wallDist > 0.0f && shootBots(origin, dir, wd.range, wallDist, wd, botHit)) hit = botHit;
            tracers.push_back({muzzle, hit, 0.09f});
            firedNow = true;
        }
    }
}


// ============================================================ bots, combate e mira assistida
namespace {
// raio (direcao unitaria) contra cilindro vertical; t = distancia da entrada
bool rayVCylinder(const Vec3& o, const Vec3& d, float cx, float cz, float r, float y0, float y1, float& t) {
    float t0 = 0.0f, t1 = 1e9f;
    if (std::fabs(d.y) < 1e-6f) { if (o.y < y0 || o.y > y1) return false; }
    else {
        float a = (y0 - o.y) / d.y, b = (y1 - o.y) / d.y;
        if (a > b) std::swap(a, b);
        t0 = std::max(t0, a); t1 = std::min(t1, b);
    }
    float ox = o.x - cx, oz = o.z - cz, A = d.x * d.x + d.z * d.z;
    if (A < 1e-9f) { if (ox * ox + oz * oz > r * r) return false; }
    else {
        float B = ox * d.x + oz * d.z, C = ox * ox + oz * oz - r * r, disc = B * B - A * C;
        if (disc < 0.0f) return false;
        float sq = std::sqrt(disc);
        t0 = std::max(t0, (-B - sq) / A); t1 = std::min(t1, (-B + sq) / A);
    }
    if (t0 > t1) return false;
    t = t0;
    return true;
}
bool raySphere(const Vec3& o, const Vec3& d, const Vec3& c, float r, float& t) {
    Vec3 oc = o - c;
    float b = dot(oc, d), cc = dot(oc, oc) - r * r, disc = b * b - cc;
    if (disc < 0.0f) return false;
    float sq = std::sqrt(disc), t0 = -b - sq;
    if (t0 < 0.0f) { t0 = -b + sq; if (t0 < 0.0f) return false; }
    t = t0;
    return true;
}
// ponto do espaco do modelo -> mundo (mesma matriz do CharacterRenderer: escala 1,8, +0,5 em y, giro em yaw)
Vec3 modelPoint(const Vec3& feet, float yaw, const Vec3& m) {
    float c = std::cos(yaw), s = std::sin(yaw);
    Vec3 q = (m + Vec3(0, 0.5f, 0)) * 1.8f;
    return feet + Vec3(c * q.x + s * q.z, q.y, -s * q.x + c * q.z);
}
const int kBotWeapons[3] = {kRifle, kRifle, kSmg};
}  // namespace

int Match::botsAlive() const {
    int n = 0;
    for (const Bot& b : bots) n += b.alive ? 1 : 0;
    return n;
}

int Match::activeScope() const {
    if (!scoped || currentWeapon() == kNoWeapon) return kScopeNone;
    return currentWeapon() == kAwm ? kScopeAwm : kScopeRedDot + scopeSel;
}

bool Match::validSpot(const World& w, float x, float z) const {
    const float lim = World::kSize * 0.5f - 30.0f;
    if (std::fabs(x) > lim || std::fabs(z) > lim) return false;
    float h = w.terrainHeight(x, z);
    return h > 1.5f && w.waterDistance(x, z, h) > 4.0f;
}

void Match::respawnBot(Bot& b, const Vec3& around, const World& w, float minD, float maxD) {
    Vec3 p = around;
    for (int i = 0; i < 80; ++i) {
        float a = rnd() * 6.2831853f, d = minD + (maxD - minD) * rnd();
        float x = around.x + std::sin(a) * d, z = around.z + std::cos(a) * d;
        if (validSpot(w, x, z)) { p = Vec3(x, w.groundHeight(x, z), z); break; }
    }
    b.body.reset(p);
    b.body.yaw = rnd() * 6.2831853f;
    b.alive = true; b.health = 100.0f; b.deadT = 0.0f;
    b.weapon = kBotWeapons[int(rnd() * 3.0f) % 3];
    b.mag = kWeaponDefs[b.weapon].mag; b.reloadT = -1.0f;
    b.state = 0; b.sees = false; b.seeT = 0.0f; b.alertT = 0.0f; b.goalT = 0.0f; b.burstLeft = 0; b.pauseT = 0.5f + rnd(); b.crouch = false;
    b.stuckRef = p; b.stuckT = 0.0f; b.losT = rnd() * 0.2f;
    b.anim.snap();
}

void Match::spawnBots(const Vec3& around, const World& w, int count) {
    bots.clear();
    bots.resize(size_t(count));
    for (int i = 0; i < count; ++i) {
        Bot& b = bots[size_t(i)];
        b.id = i;
        // os dois primeiros nascem perto (briga rapida), os outros mais longe
        respawnBot(b, around, w, i < 2 ? 28.0f : 40.0f, i < 2 ? 45.0f : 85.0f);
    }
    alive = 1 + botsAlive();
}

void Match::respawnPlayer(Player& player, const World& w) {
    Vec3 best = player.pos; float bestD = -1.0f;
    for (int i = 0; i < 24; ++i) {
        float x = 0, z = 0; bool ok = false;
        for (int k = 0; k < 30 && !ok; ++k) {
            x = (rnd() - 0.5f) * (World::kSize - 140.0f); z = (rnd() - 0.5f) * (World::kSize - 140.0f);
            ok = validSpot(w, x, z);
        }
        if (!ok) continue;
        float dmin = 1e9f;
        for (const Bot& b : bots) if (b.alive) dmin = std::min(dmin, std::hypot(b.body.pos.x - x, b.body.pos.z - z));
        if (dmin > bestD) { bestD = dmin; best = Vec3(x, w.groundHeight(x, z), z); }
    }
    player.reset(best);
    health = 100.0f; armor = 0.0f; phase = Phase::Playing; stance = stanceGoal_ = 0; crouching = prone = scoped = false; reloadT_ = -1.0f;
    mag[current] = std::max(mag[current], 1); damageFlash = 0.0f; deadT_ = 0.0f; hurtT = 0.0f;
    say("Você renasceu");
}

// dano do jogador nos bots: acha o primeiro bot (cabeca ou corpo) antes de qualquer parede; devolve true se acertou
bool Match::shootBots(const Vec3& o, const Vec3& d, float range, float wallDist, const WeaponDef& wd, Vec3& endPoint) {
    int bi = -1; bool head = false; float bt = std::min(range, wallDist);
    for (size_t i = 0; i < bots.size(); ++i) {
        const Bot& b = bots[i];
        if (!b.alive) continue;
        const Vec3& p = b.body.pos;
        float dx = p.x - o.x, dz = p.z - o.z;
        if (dx * dx + dz * dz > (range + 2.0f) * (range + 2.0f)) continue;
        float t;
        if (raySphere(o, d, p + Vec3(0, b.headY(), 0), kBotHeadR, t) && t < bt) { bt = t; bi = int(i); head = true; }
        if (rayVCylinder(o, d, p.x, p.z, kBotBodyR, p.y + 0.05f, p.y + b.headY() - kBotHeadR * 0.6f, t) && t < bt) { bt = t; bi = int(i); head = false; }
    }
    if (bi < 0) return false;
    Bot& b = bots[size_t(bi)];
    float falloff = wd.range > 300.0f ? 1.0f : 1.0f - 0.35f * (bt / wd.range);
    int dmg = std::max(1, int(wd.damage * falloff * (head ? wd.headMul : 1.0f) + 0.5f));
    endPoint = o + d * bt;
    if (b.remote) {   // online: o servidor decide a vida; aqui so o efeito e o relato do acerto
        b.health = std::max(1.0f, b.health - float(dmg));
        b.hurtT = 0.25f; b.anim.hit();
        hitMarker = 1.0f; hitMarkerHead = head ? 1.0f : 0.0f; hitKill = false;
        pops.push_back({endPoint + Vec3(0, 0.15f, 0), dmg, head, 0.95f, (rnd() - 0.5f) * 0.6f});
        netHits.push_back({b.netId, dmg, int(&wd - kWeaponDefs), head});
        return true;
    }
    b.health -= float(dmg);
    b.hurtT = 0.25f; b.anim.hit();
    b.alertT = 8.0f; b.lastSeen = o;   // procura de onde veio o tiro
    b.state = 1;
    hitMarker = 1.0f; hitMarkerHead = head ? 1.0f : 0.0f; hitKill = false;
    pops.push_back({endPoint + Vec3(0, 0.15f, 0), dmg, head, 0.95f, (rnd() - 0.5f) * 0.6f});
    if (b.health <= 0.0f) {
        b.alive = false; b.health = 0.0f; b.deadT = 0.0f; b.respawnT = 7.0f; b.crouch = false;
        hitKill = true; ++kills; if (head) ++headshots;
        say(std::string("Você eliminou Bot ") + std::to_string(b.id + 1) + (head ? " (tiro na cabeça)" : ""));
        loot.push_back({b.body.pos, b.weapon, false});
        loot.push_back({b.body.pos + Vec3(0.7f, 0, 0.4f), kItemAmmo, false});
    }
    return true;
}

// bot mais proximo da mira (dentro do cone, a vista): a mira fica VERMELHA e, ao atirar, e puxada ate o peito dele
bool Match::findAssistTarget(const Vec3& camPos, const Vec3& fwd, const World& w, int& idx, float& ang, Vec3& dirToChest) const {
    const int w0 = currentWeapon();
    if (w0 == kNoWeapon) return false;
    const float mag = kScopeMag[activeScope()];
    idx = -1; ang = 1e9f;
    for (size_t i = 0; i < bots.size(); ++i) {
        const Bot& b = bots[i];
        if (!b.alive) continue;
        Vec3 chest = b.body.pos + Vec3(0, b.crouch ? 0.85f : 1.25f, 0);
        Vec3 v = chest - camPos;
        float dist = length(v);
        if (dist < 1.5f || dist > std::min(kWeaponDefs[w0].range * 0.7f, 140.0f)) continue;
        Vec3 dv = v * (1.0f / dist);
        float a = std::acos(clampf(dot(fwd, dv), -1.0f, 1.0f));
        float thr = clampf(std::atan2(1.6f, dist), 0.03f, 0.18f) / std::sqrt(std::max(1.0f, mag));
        if (a > thr || a >= ang) continue;
        Vec3 hit;
        if (raycastWorld(w, camPos, dv, dist - 0.6f, hit)) continue;   // atras de parede/terreno
        idx = int(i); ang = a; dirToChest = dv;
    }
    return idx >= 0;
}

// mira assistida (fixa, nao ajustavel): com o tiro apertado e a mira vermelha (bot perto), a mira e puxada ate o PEITO e FICA
// travada nele (acompanha o bot) enquanto o tiro estiver apertado. Se a mira ja estava na cabeca ao comecar, nao puxa (deixa o headshot).
// outDir = direcao do tiro; assistYaw/assistPitch = quanto a camera deve girar neste quadro.
bool Match::computeAssist(float dt, const Vec3& camPos, const Vec3& fwd, Vec3& outDir, const World& w) {
    if (aimAssist <= 0.0f) { assistLock_ = -1; return false; }
    int best = -1; float bestAng = 0.0f; Vec3 bestDir;
    if (assistLock_ >= 0) {   // ja travado: segue o mesmo bot enquanto vivo, visivel e perto da mira
        const Bot& lb = bots[size_t(assistLock_)];
        Vec3 chest = lb.body.pos + Vec3(0, lb.crouch ? 0.85f : 1.25f, 0), v = chest - camPos;
        float dist = length(v);
        bool ok = lb.alive && dist > 1.0f;
        if (ok) {
            bestDir = v * (1.0f / dist);
            bestAng = std::acos(clampf(dot(fwd, bestDir), -1.0f, 1.0f));
            Vec3 hit;
            ok = bestAng < 0.45f && !raycastWorld(w, camPos, bestDir, dist - 0.6f, hit);
        }
        if (ok) best = assistLock_; else assistLock_ = -1;
    }
    if (best < 0) {
        if (!findAssistTarget(camPos, fwd, w, best, bestAng, bestDir)) return false;
        const Bot& b = bots[size_t(best)];
        float t;
        if (raySphere(camPos, fwd, b.body.pos + Vec3(0, b.headY(), 0), kBotHeadR + 0.08f, t)) return false;   // ja na cabeca: deixa o jogador
        assistLock_ = best;
    }
    float rate = 34.0f * aimAssist * (fireHeldT_ < 0.25f ? 1.6f : 1.0f);
    float k = 1.0f - std::exp(-rate * dt);
    if (bestAng < 0.02f) { k = 1.0f; }   // praticamente no peito: gruda
    outDir = bestAng < 0.02f ? bestDir : normalize(fwd + (bestDir - fwd) * k);
    float yawNow = std::atan2(-fwd.x, -fwd.z), pitchNow = -std::asin(clampf(fwd.y, -1.0f, 1.0f));
    float yawT = std::atan2(-bestDir.x, -bestDir.z), pitchT = -std::asin(clampf(bestDir.y, -1.0f, 1.0f));
    assistYaw = wrapAngle(yawT - yawNow) * k;
    assistPitch = (pitchT - pitchNow) * k;
    assistActive = true;
    return true;
}

// tiro de um bot no jogador (hitscan com erro de pontaria que cresce com a distancia)
void Match::botShoot(Bot& b, const Vec3& eye, const Vec3& chest, float dist, Player& pl, const World& w) {
    const WeaponDef& wd = kWeaponDefs[b.weapon];
    Vec3 toT = (chest - eye) * (1.0f / std::max(dist, 0.1f));
    float sigma = 0.030f + 0.0008f * dist;
    if (speed_ > 3.0f) sigma *= 1.35f;
    if (b.seeT < 1.0f) sigma *= 1.4f;   // primeiras rajadas mais erradas
    Vec3 dir = normalize(toT + Vec3(rnd() - 0.5f, rnd() - 0.5f, rnd() - 0.5f) * (2.0f * sigma));
    Vec3 wallHit;
    float range = std::min(wd.range, dist + 4.0f);
    raycastWorld(w, eye, dir, range, wallHit);
    float wallDist = length(wallHit - eye), t = 0.0f;
    const float top = playerTop();
    bool hit = false, head = false;
    if (phase == Phase::Playing && rayVCylinder(eye, dir, pl.pos.x, pl.pos.z, 0.34f, pl.pos.y, pl.pos.y + top, t) && t < wallDist) {
        hit = true;
        head = !prone && eye.y + dir.y * t > pl.pos.y + top - 0.25f;
    }
    Vec3 mz = b.muzzleWorld;
    tracers.push_back({mz, hit ? eye + dir * t : wallHit, 0.09f});
    b.anim.fire();
    b.aimHold = 1.5f;
    if (hit) {
        takeDamage(wd.damage * botDamageScale * (head ? 1.7f : 1.0f), b.id);
        hurtT = 1.2f;
        hurtHeading = std::atan2(b.body.pos.x - pl.pos.x, -(b.body.pos.z - pl.pos.z));
    }
}

void Match::updateBots(float dt, Player& pl, const World& w) {
    const bool playerAlive = phase == Phase::Playing;
    const Vec3 pp = pl.pos;
    const float top = playerTop();
    const Vec3 pChest = pp + Vec3(0, top * 0.7f, 0);
    for (Bot& b : bots) {
        if (b.remote) {   // jogador online: so animacao (posicao/estado ja foram copiados da rede)
            AnimInput ai = b.netAi; ai.armed = true; ai.dead = !b.alive;
            if (!b.alive) b.deadT += dt; else b.deadT = 0.0f;
            b.hurtT = std::max(0.0f, b.hurtT - dt);
            b.anim.update(dt, ai);
            b.muzzleWorld = modelPoint(b.body.pos, b.body.yaw, b.anim.muzzleModel());
            continue;
        }
        if (!b.alive) {
            b.deadT += dt; b.respawnT -= dt;
            AnimInput ai; ai.dead = true; ai.armed = true;
            b.anim.update(dt, ai);
            if (b.respawnT <= 0.0f && botRespawn) respawnBot(b, pp, w, 45.0f, 85.0f);
            continue;
        }
        if (botsFrozen) { AnimInput ai; ai.armed = true; ai.aiming = true; b.anim.update(dt, ai); b.muzzleWorld = modelPoint(b.body.pos, b.body.yaw, b.anim.muzzleModel()); continue; }
        const Vec3 bp = b.body.pos;
        b.hurtT = std::max(0.0f, b.hurtT - dt);
        b.alertT = std::max(0.0f, b.alertT - dt);
        b.aimHold = std::max(0.0f, b.aimHold - dt);
        b.fireCd = std::max(0.0f, b.fireCd - dt);
        const Vec3 eye = bp + Vec3(0, b.crouch ? 1.05f : 1.55f, 0);
        Vec3 toP = pChest - eye;
        float dist = length(toP);
        // percepcao: linha de visada (a cada ~0,15 s), campo de visao e alerta ao ser atingido
        b.losT -= dt;
        if (b.losT <= 0.0f) {
            b.losT = 0.12f + 0.06f * rnd();
            bool los = false;
            if (playerAlive && dist < 120.0f && dist > 0.5f) {
                Vec3 flat = normalize(Vec3(toP.x, 0, toP.z));
                float cosA = flat.x * std::sin(b.body.yaw) + flat.z * std::cos(b.body.yaw);
                bool inView = dist < 30.0f || cosA > 0.15f || b.alertT > 0.0f;
                if (inView) { Vec3 hit; los = !raycastWorld(w, eye, toP * (1.0f / dist), dist - 0.6f, hit); }
            }
            b.sees = los;
        }
        if (b.sees) { b.seeT += dt; b.lastSeen = pp; b.alertT = 6.0f; b.state = 1; }
        else { b.seeT = 0.0f; if (b.state == 1) b.state = b.alertT > 0.0f ? 2 : 0; if (b.state == 2 && b.alertT <= 0.0f) b.state = 0; }
        if (!playerAlive && b.state != 0) { b.state = 0; b.sees = false; }

        // movimento desejado
        Vec3 mv(0, 0, 0); bool run = false, jump = false; float sc = 1.0f;
        const float pref = b.weapon == kSmg ? 12.0f : (b.weapon == kPistol ? 14.0f : 24.0f);
        if (b.state == 1 && b.sees) {
            Vec3 flat = normalize(Vec3(toP.x, 0, toP.z));
            Vec3 strafe(flat.z * b.strafeDir, 0, -flat.x * b.strafeDir);
            b.strafeT -= dt;
            if (b.strafeT <= 0.0f) { if (rnd() < 0.6f) b.strafeDir = -b.strafeDir; b.strafeT = 0.8f + 1.4f * rnd(); }
            if (dist > pref + 8.0f) { mv = flat; run = dist > 40.0f; sc = 1.0f; }
            else if (dist < pref - 6.0f) { mv = flat * -0.7f + strafe * 0.6f; sc = 0.8f; }
            else { mv = strafe; sc = b.pauseT > 0.0f ? 0.8f : 0.45f; }
            b.crouchT -= dt;
            if (b.crouchT <= 0.0f) { b.crouch = dist > 14.0f && b.pauseT > 0.0f && rnd() < 0.35f; b.crouchT = 0.9f + rnd(); }
            if (b.crouch) sc *= 0.55f;
        } else {
            b.crouch = false;
            if (b.state == 2) {
                mv = Vec3(b.lastSeen.x - bp.x, 0, b.lastSeen.z - bp.z);
                run = true;
                if (length(mv) < 4.0f) { b.alertT = 0.0f; b.state = 0; mv = Vec3(0, 0, 0); }
            } else {
                b.goalT -= dt;
                float gd = std::hypot(b.goal.x - bp.x, b.goal.z - bp.z);
                if (b.goalT <= 0.0f || gd < 2.5f) {
                    for (int k = 0; k < 20; ++k) {
                        float a = rnd() * 6.2831853f, d = 25.0f + 40.0f * rnd();
                        float x = bp.x + std::sin(a) * d, z = bp.z + std::cos(a) * d;
                        if (validSpot(w, x, z)) { b.goal = Vec3(x, 0, z); break; }
                    }
                    b.goalT = 12.0f + 8.0f * rnd();
                }
                mv = Vec3(b.goal.x - bp.x, 0, b.goal.z - bp.z); sc = 0.8f;
            }
        }
        if (b.body.swimming()) { b.goalT = 0.0f; run = false; }
        if (zone.active && zone.distToEdge(bp) > -10.0f && b.state != 1) {
            // fora (ou quase fora) da zona segura: corre para dentro dela
            float a = rnd() * 6.2831853f, rr = zone.tr * 0.55f * rnd();
            b.goal = Vec3(zone.tx + std::sin(a) * rr, 0, zone.tz + std::cos(a) * rr);
            mv = Vec3(b.goal.x - bp.x, 0, b.goal.z - bp.z); run = true; sc = 1.0f;
        }
        // preso? (andou pouco quando devia andar): muda de rumo e pula
        b.stuckT += dt;
        if (b.stuckT > 1.2f) {
            float moved = std::hypot(bp.x - b.stuckRef.x, bp.z - b.stuckRef.z);
            if (length(mv) > 0.1f && moved < 0.7f) { b.goalT = 0.0f; b.strafeDir = -b.strafeDir; b.jumpT = 0.4f; }
            b.stuckRef = bp; b.stuckT = 0.0f;
        }
        if (b.jumpT > 0.0f) { b.jumpT -= dt; jump = true; }

        const float y0 = b.body.yaw;
        b.body.speedScale = sc;
        Vec3 before = bp;
        if (length(mv) > 0.01f) { Vec3 d = normalize(mv); b.body.update(dt, 0.0f, 1.0f, std::atan2(-d.x, -d.z), jump, run, w); }
        else b.body.update(dt, 0.0f, 0.0f, 0.0f, false, false, w);
        b.speed = std::hypot(b.body.pos.x - before.x, b.body.pos.z - before.z) / std::max(dt, 1e-4f);
        // empurra para longe do jogador (sem atravessar)
        {
            float dx = b.body.pos.x - pp.x, dz = b.body.pos.z - pp.z, d2 = dx * dx + dz * dz;
            if (d2 < 0.8f * 0.8f && std::fabs(b.body.pos.y - pp.y) < 1.5f) {
                float d = std::sqrt(std::max(d2, 1e-4f)), push = 0.8f - d;
                b.body.pos.x += dx / d * push; b.body.pos.z += dz / d * push;
            }
        }
        // mira no jogador quando em combate (o corpo gira de forma limitada)
        if (b.state == 1 && b.sees) {
            float target = std::atan2(toP.x, toP.z);
            b.body.yaw = y0 + wrapAngle(target - y0) * (1.0f - std::exp(-9.0f * dt));
        }
        b.muzzleWorld = modelPoint(b.body.pos, b.body.yaw, b.anim.muzzleModel());

        // tiro em rajadas
        if (b.reloadT >= 0.0f) { b.reloadT += dt; if (b.reloadT >= Animator::kReloadTime) { b.mag = kWeaponDefs[b.weapon].mag; b.reloadT = -1.0f; } }
        if (b.state == 1 && b.sees && b.seeT > 0.45f && playerAlive && b.reloadT < 0.0f) {
            if (b.mag <= 0) { b.reloadT = 0.0f; b.anim.reload(); }
            else if (b.pauseT > 0.0f) b.pauseT -= dt;
            else {
                if (b.burstLeft <= 0) b.burstLeft = 3 + int(rnd() * 5.0f);
                if (b.fireCd <= 0.0f) {
                    botShoot(b, b.body.pos + Vec3(0, b.crouch ? 1.05f : 1.55f, 0), pChest, dist, pl, w);
                    b.fireCd = 1.0f / (kWeaponDefs[b.weapon].rate * 0.40f);
                    --b.mag; --b.burstLeft;
                    if (b.burstLeft <= 0) b.pauseT = 0.5f + 0.9f * rnd();
                }
            }
        }
        AnimInput ai;
        ai.armed = true; ai.speed = b.speed * 0.55f; ai.vy = b.body.verticalSpeed(); ai.grounded = b.body.grounded();
        ai.swimming = b.body.swimming(); ai.crouching = b.crouch; ai.aiming = (b.state == 1 && b.sees) || b.aimHold > 0.0f;
        b.anim.update(dt, ai);
    }
}


// ============================================================ zona segura
namespace {
// fases: raio alvo (m), espera antes de encolher (s), tempo encolhendo (s), dano/s fora
struct ZonePhase { float r, wait, shrink, dps; };
constexpr ZonePhase kZonePhases[] = {
    {420.0f, 45.0f, 35.0f, 1.0f}, {300.0f, 40.0f, 30.0f, 2.0f}, {205.0f, 35.0f, 28.0f, 3.0f},
    {140.0f, 32.0f, 25.0f, 5.0f}, {90.0f, 30.0f, 22.0f, 8.0f}, {55.0f, 28.0f, 20.0f, 12.0f},
    {30.0f, 25.0f, 18.0f, 18.0f}, {12.0f, 22.0f, 15.0f, 25.0f},
};
constexpr int kZonePhaseCount = 8;
}  // namespace

void Match::startZone(const World& world) {
    Vec3 dc = world.demoCenter();
    zone.active = true;
    zone.cx = dc.x; zone.cz = dc.z; zone.r = World::kSize * 0.62f;   // comeca cobrindo a ilha
    zone.phase = 0; zone.state = 0;
    zone.timer = kZonePhases[0].wait;
    zone.dps = kZonePhases[0].dps;
    float maxOff = std::max(0.0f, zone.r - kZonePhases[0].r) * 0.55f;
    float a = rnd() * 6.2831853f, d = maxOff * rnd();
    zone.tx = zone.cx + std::sin(a) * d; zone.tz = zone.cz + std::cos(a) * d; zone.tr = kZonePhases[0].r;
    say("Zona segura marcada no mapa");
}

void Match::applyNetZone(float cx, float cz, float r, float tx, float tz, float tr, int phase, int state, float timer, float dps) {
    zone.active = true; zone.cx = cx; zone.cz = cz; zone.r = r;
    zone.tx = tx; zone.tz = tz; zone.tr = tr;
    zone.phase = phase; zone.state = state; zone.timer = timer; zone.dps = dps;
}

void Match::updateZone(float dt, Player& player, const World& world) {
    (void)world;
    if (!zone.active || !zoneEnabled) return;
    if (!online) {   // offline o cliente manda na zona; online quem manda e o servidor (applyNetZone)
        if (zone.state == 0) {          // esperando
            zone.timer -= dt;
            if (zone.timer <= 0.0f) {
                zone.state = 1; zone.timer = kZonePhases[zone.phase].shrink;
                say("A zona segura está encolhendo!");
            }
        } else if (zone.state == 1) {   // encolhendo: interpola centro e raio ate o alvo
            float total = kZonePhases[zone.phase].shrink;
            float f = dt / std::max(0.01f, zone.timer);
            zone.cx += (zone.tx - zone.cx) * std::min(1.0f, f);
            zone.cz += (zone.tz - zone.cz) * std::min(1.0f, f);
            zone.r += (zone.tr - zone.r) * std::min(1.0f, f);
            zone.timer -= dt;
            (void)total;
            if (zone.timer <= 0.0f) {
                zone.cx = zone.tx; zone.cz = zone.tz; zone.r = zone.tr;
                ++zone.phase;
                if (zone.phase >= kZonePhaseCount) { zone.state = 2; zone.timer = 0.0f; }
                else {
                    zone.state = 0; zone.timer = kZonePhases[zone.phase].wait; zone.dps = kZonePhases[zone.phase].dps;
                    float maxOff = std::max(0.0f, zone.r - kZonePhases[zone.phase].r) * 0.7f;
                    float a = rnd() * 6.2831853f, d = maxOff * rnd();
                    zone.tx = zone.cx + std::sin(a) * d; zone.tz = zone.cz + std::cos(a) * d; zone.tr = kZonePhases[zone.phase].r;
                    say("Nova zona segura marcada");
                }
            }
        }
        // dano fora da zona: jogador e bots (offline)
        if (phase == Phase::Playing && zone.distToEdge(player.pos) > 0.0f) takeDamage(zone.dps * dt, -2);
        for (Bot& b : bots) {
            if (b.remote || !b.alive) continue;
            if (zone.distToEdge(b.body.pos) > 0.0f) {
                b.health -= zone.dps * dt;
                if (b.health <= 0.0f) { b.alive = false; b.health = 0.0f; b.deadT = 0.0f; b.respawnT = 7.0f; say("Um bot morreu fora da zona"); }
            }
        }
    }
    zone.playerOutside = phase == Phase::Playing && zone.distToEdge(player.pos) > 0.0f;
}

}  // namespace br
