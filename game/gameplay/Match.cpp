#include "gameplay/Match.h"
#include <algorithm>
#include <cmath>

namespace br {

const WeaponDef kWeaponDefs[3] = {
    {"Pistola", 12, 24.0f, 4.5f, 0.010f, 120.0f},
    {"Fuzil", 30, 28.0f, 9.0f, 0.016f, 220.0f},
    {"Submetralhadora", 25, 19.0f, 13.0f, 0.030f, 150.0f},
};
const char* const kItemNames[kItemTypeCount] = {"Pistola", "Fuzil", "Submetralhadora", "Munição", "Kit médico", "Colete"};

namespace {
constexpr float kPlaneAlt = 150.0f, kPlaneSpeed = 42.0f;
constexpr float kChuteAlt = 80.0f;   // abre sozinho abaixo disso
uint32_t hash32(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
}  // namespace

bool raycastWorld(const World& w, const Vec3& o, const Vec3& d, float maxDist, Vec3& hit) {
    const float step = 0.4f;
    Vec3 prev = o;
    for (float t = step; t <= maxDist; t += step) {
        Vec3 p = o + d * t;
        float th = w.terrainHeight(p.x, p.z);
        bool hitSomething = p.y < th;
        if (!hitSomething) {
            for (const CircleCollider& c : w.circles()) {
                if (p.y < c.y0 || p.y > c.y1) continue;
                float dx = p.x - c.x, dz = p.z - c.z;
                if (dx * dx + dz * dz < c.r * c.r) { hitSomething = true; break; }
            }
        }
        if (!hitSomething) {
            for (const BoxCollider& b : w.boxes()) {
                if (p.y < b.y0 || p.y > b.y1) continue;
                float dx = p.x - b.x, dz = p.z - b.z;
                if (dx * dx + dz * dz > (b.hx + b.hz + 1.0f) * (b.hx + b.hz + 1.0f)) continue;
                float c = std::cos(b.yaw), s = std::sin(b.yaw);
                float lx = c * dx - s * dz, lz = s * dx + c * dz;
                if (std::fabs(lx) < b.hx && std::fabs(lz) < b.hz) { hitSomething = true; break; }
            }
        }
        if (hitSomething) { hit = lerp(prev, p, 0.5f); return true; }
        prev = p;
    }
    hit = o + d * maxDist;
    return false;
}

void Match::init(const World& world) {
    loot.clear();
    const std::vector<LootSpot>& spots = world.lootSpots();
    for (size_t i = 0; i < spots.size(); ++i) {
        float r = float(hash32(uint32_t(i) * 7919u + 13u) & 0xFFFF) / 65535.0f;
        int type = r < 0.10f ? kItemRifle : r < 0.22f ? kItemSmg : r < 0.34f ? kItemPistol : r < 0.64f ? kItemAmmo : r < 0.84f ? kItemMedkit : kItemArmor;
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
    weapon[0] = kPistol; weapon[1] = kNoWeapon; mag[0] = 12; mag[1] = 0; current = 0; reserve = 36;
    crouching = scoped = false; reloadT_ = -1.0f; feed.clear(); tracers.clear();
}

float Match::planeProgress() const { return clampf(planeT_ * kPlaneSpeed / length(planeEnd_ - planeStart_), 0.0f, 1.0f); }

float Match::altitudeAboveGround(const World& w) const { return airPos.y - w.terrainHeight(airPos.x, airPos.z); }

void Match::takeDamage(float d) {
    if (phase == Phase::Dead) return;
    float absorbed = std::min(armor, d * 0.5f);
    armor -= absorbed;
    health -= d - absorbed;
    damageFlash = 1.0f;
    if (health <= 0.0f) { health = 0.0f; phase = Phase::Dead; say("Você foi eliminado"); }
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
                say("Pouso! Procure armas e itens nas casas");
            }
            break;
        }
        case Phase::Playing:
            playing(dt, in, camYaw, camPos, camForward, muzzle, player, world);
            break;
        case Phase::Dead:
            break;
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
    // a arma mira para onde a camera olha enquanto atira/mira
    bool aiming = (in.fire && currentWeapon() != kNoWeapon) || scoped;
    if (aiming) aimTimer_ = 2.5f; else aimTimer_ = std::max(0.0f, aimTimer_ - dt);
    player.speedScale = prone ? 0.25f : crouching ? 0.55f : (aimTimer_ > 0.0f && currentWeapon() != kNoWeapon ? 0.8f : 1.0f);
    float mag01 = std::min(1.0f, std::hypot(in.moveX, in.moveY));
    bool run = mag01 > 0.88f && stance == 0 && !(in.fire);
    Vec3 before = player.pos;
    player.update(dt, in.moveX, in.moveY, camYaw, (jumpPressed || (in.jumpHeld && stance == 0)), run, world);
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
    cooldown_ = std::max(0.0f, cooldown_ - dt);
    if (reloadT_ >= 0.0f) {
        reloadT_ += dt;
        if (reloadT_ >= Animator::kReloadTime) {
            int need = kWeaponDefs[w].mag - mag[current], take = std::min(need, reserve);
            mag[current] += take; reserve -= take; reloadT_ = -1.0f;
        }
    }
    if (w != kNoWeapon) {
        bool wantReload = in.reload || (mag[current] == 0 && in.fire);
        if (wantReload && reloadT_ < 0.0f && mag[current] < kWeaponDefs[w].mag && reserve > 0 && !player.swimming()) { reloadT_ = 0.0f; reloadNow = true; }
        if (in.fire && reloadT_ < 0.0f && cooldown_ <= 0.0f && mag[current] > 0 && !player.swimming()) {
            const WeaponDef& wd = kWeaponDefs[w];
            cooldown_ = 1.0f / wd.rate;
            mag[current]--;
            Vec3 dir = camForward;
            dir = normalize(dir + Vec3(rnd() - 0.5f, rnd() - 0.5f, rnd() - 0.5f) * (wd.spread * 2.0f));
            float toPlayer = length(player.pos + Vec3(0, 1.2f, 0) - camPos);
            Vec3 origin = camPos + dir * (toPlayer + 0.6f);
            Vec3 hit;
            raycastWorld(world, origin, dir, wd.range, hit);
            tracers.push_back({muzzle, hit, 0.09f});
            firedNow = true;
        }
    }
}

}  // namespace br
