#pragma once
#include <string>
#include <vector>
#include "character/Animator.h"
#include "input/TouchControls.h"
#include "math/Math.h"
#include "player/Player.h"
#include "world/World.h"

namespace br {

enum class Phase { Plane, Freefall, Parachute, Playing, Dead };
enum ItemType { kItemPistol = 0, kItemRifle, kItemSmg, kItemAmmo, kItemMedkit, kItemArmor, kItemTypeCount };
enum WeaponId { kNoWeapon = -1, kPistol = 0, kRifle = 1, kSmg = 2 };

struct WeaponDef { const char* name; int mag; float damage; float rate; float spread; float range; };
extern const WeaponDef kWeaponDefs[3];
extern const char* const kItemNames[kItemTypeCount];

struct LootItem { Vec3 pos; int type; bool taken; };
struct Tracer { Vec3 a, b; float life; };
struct FeedLine { std::string text; float life; };

// Raio contra terreno, arvores/pedras (cilindros) e paredes de casas (caixas). Devolve true se bateu; hit = ponto de impacto.
bool raycastWorld(const World& w, const Vec3& origin, const Vec3& dir, float maxDist, Vec3& hit);

// Regras da partida (sem GL): voo no aviao -> queda livre -> paraquedas -> jogo; armas, municao, recarga, tiro por raio,
// itens no chao (3 por casa), vida/colete/kits. Testavel sem tela.
class Match {
public:
    void init(const World& world);
    // camYaw/camForward/camPos: camera atual (a mira e o centro da tela). muzzle: ponta do cano em coordenadas do mundo.
    void update(float dt, const TouchState& in, float camYaw, const Vec3& camPos, const Vec3& camForward, const Vec3& muzzle, Player& player, const World& world);

    Phase phase = Phase::Plane;
    // aviao
    Vec3 planePos; float planeYaw = 0.0f, propAngle = 0.0f;
    // jogador fora do chao (queda livre / paraquedas)
    Vec3 airPos; Vec3 airVel; float airYaw = 0.0f, canopy = 0.0f;
    // estado
    float health = 100.0f, armor = 0.0f, damageFlash = 0.0f, hitMarker = 0.0f;
    int kills = 0, alive = 1, medkits = 1;
    int weapon[2] = {kPistol, kNoWeapon}, mag[2] = {12, 0}, current = 0, reserve = 36;
    bool crouching = false, prone = false, scoped = false;
    int stance = 0;   // 0 em pe, 1 agachado, 2 deitado (a troca passa por todos os niveis)
    std::vector<LootItem> loot;
    std::vector<Tracer> tracers;
    std::vector<FeedLine> feed;
    int nearLoot = -1;
    bool firedNow = false, reloadNow = false;
    float planeProgress() const;  // 0..1 ao longo da rota

    int currentWeapon() const { return weapon[current]; }
    bool reloading() const { return reloadT_ >= 0.0f; }
    float altitudeAboveGround(const World& w) const;
    const Vec3& playerPosition(const Player& p) const { return phase == Phase::Playing || phase == Phase::Dead ? p.pos : airPos; }
    AnimInput animInput(const Player& p) const;
    float playerYaw(const Player& p) const { return phase == Phase::Playing || phase == Phase::Dead ? p.yaw : airYaw; }
    void say(const std::string& s) { feed.push_back({s, 4.5f}); if (feed.size() > 4) feed.erase(feed.begin()); }
    void takeDamage(float d);

private:
    void leavePlane(const Vec3& camForward);
    void playing(float dt, const TouchState& in, float camYaw, const Vec3& camPos, const Vec3& camForward, const Vec3& muzzle, Player& player, const World& world);
    Vec3 planeStart_, planeEnd_;
    int stanceGoal_ = 0; float stanceTimer_ = 0.0f;
    float planeT_ = 0.0f, cooldown_ = 0.0f, reloadT_ = -1.0f, aimTimer_ = 0.0f, freefallT_ = 0.0f, speed_ = 0.0f, vy_ = 0.0f;
    bool grounded_ = true, swimming_ = false;
    Vec3 lastPos_;
    uint32_t rng_ = 99991u;
    float rnd() { rng_ = rng_ * 1664525u + 1013904223u; return float(rng_ >> 8) / 16777216.0f; }
};

}  // namespace br
