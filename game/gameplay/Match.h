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
enum ItemType { kItemPistol = 0, kItemRifle, kItemSmg, kItemAwm, kItemAmmo, kItemMedkit, kItemArmor, kItemTypeCount };
enum WeaponId { kNoWeapon = -1, kPistol = 0, kRifle = 1, kSmg = 2, kAwm = 3, kWeaponCount = 4 };   // mesma ordem de ItemType

struct WeaponDef { const char* name; int mag; float damage; float rate; float spread; float range; float headMul; };
extern const WeaponDef kWeaponDefs[kWeaponCount];

// Miras: ponto vermelho (leve aproximacao), 2x, 4x e a luneta da AWM (8x). Cada uma tem sensibilidade propria.
enum ScopeType { kScopeNone = 0, kScopeRedDot, kScope2x, kScope4x, kScopeAwm, kScopeCount };
extern const float kScopeMag[kScopeCount];
extern const char* const kScopeNames[kScopeCount];

// Zonas de acerto do corpo dos bots (metros): cabeca = esfera, corpo = cilindro vertical.
constexpr float kBotHeadR = 0.17f, kBotBodyR = 0.32f, kBotHeadY = 1.66f, kBotHeadYCrouch = 1.20f;
extern const char* const kItemNames[kItemTypeCount];

struct LootItem { Vec3 pos; int type; bool taken; };
struct Tracer { Vec3 a, b; float life; };
struct FeedLine { std::string text; float life; };
struct DamagePop { Vec3 pos; int dmg; bool head; float life; float dx; };   // numero de dano: cabeca = vermelho, corpo = amarelo

// Bot de treino: anda, procura o jogador, mira, atira em rajadas, recarrega, se abaixa, morre (solta a arma) e renasce.
struct Bot {
    Player body;
    Animator anim;
    int id = 0, weapon = kRifle, mag = 30, burstLeft = 0, state = 0;   // state: 0 passeia, 1 combate, 2 procura
    bool alive = false, sees = false, crouch = false;
    float health = 100.0f, deadT = 0, respawnT = 0, seeT = 0, losT = 0, alertT = 0, fireCd = 0, pauseT = 0, reloadT = -1.0f;
    float strafeDir = 1.0f, strafeT = 0, crouchT = 0, goalT = 0, stuckT = 0, speed = 0, hurtT = 0, aimHold = 0, jumpT = 0;
    Vec3 goal, lastSeen, stuckRef, muzzleWorld;
    // jogador remoto (online): sem IA; posicao/estado vem da rede
    bool remote = false, gone = false;
    int netId = 0;
    std::string name;
    AnimInput netAi;
    float headY() const { return crouch ? kBotHeadYCrouch : kBotHeadY; }
};

// Raio contra terreno, arvores/pedras (cilindros) e paredes de casas (caixas). Devolve true se bateu; hit = ponto de impacto.
bool raycastWorld(const World& w, const Vec3& origin, const Vec3& dir, float maxDist, Vec3& hit);

// Regras da partida (sem GL): voo no aviao -> queda livre -> paraquedas -> jogo; armas, municao, recarga, tiro por raio,
// itens no chao (3 por casa), vida/colete/kits. Testavel sem tela.
class Match {
public:
    // testLoadout: comeca com Fuzil + AWM e municao (para testar tiro e miras); false = so a pistola (regra normal)
    void init(const World& world, bool testLoadout = true);
    // comeca a partida com as armas escolhidas no lobby (w0/w1 = WeaponId ou kNoWeapon)
    void initWithLoadout(const World& world, int w0, int w1, int botCount);
    // camYaw/camForward/camPos: camera atual (a mira e o centro da tela). muzzle: ponta do cano em coordenadas do mundo.
    void update(float dt, const TouchState& in, float camYaw, const Vec3& camPos, const Vec3& camForward, const Vec3& muzzle, Player& player, const World& world);

    // marcacao do mapa (um ponto por vez): aparece no mapa grande, no minimapa, na bussola e na tela
    bool hasMarker = false; float markerX = 0.0f, markerZ = 0.0f;
    // ---- zona segura (safe zone): circulo que encolhe em fases; fora dela toma dano por segundo
    struct Zone {
        bool active = false;
        float cx = 0, cz = 0, r = 900;              // circulo atual
        float tx = 0, tz = 0, tr = 900;             // proximo circulo (alvo)
        int phase = 0;                              // fase atual (0 = primeira)
        int state = 0;                              // 0 esperando, 1 encolhendo, 2 fim
        float timer = 0;                            // segundos ate encolher / para terminar de encolher
        float dps = 1.0f;                           // dano por segundo fora da zona
        bool playerOutside = false;
        float distToEdge(const Vec3& p) const { return std::hypot(p.x - cx, p.z - cz) - r; }  // >0 = fora
    } zone;
    bool zoneEnabled = true;
    bool respawnAllowed = true;                     // BR ranqueado: false (morreu, acabou; colocacao conta)
    bool matchOver = false; int placement = 0;      // colocacao final (1 = vitoria) quando acaba/morre
    float matchTime = 0.0f;
    void applyNetZone(float cx, float cz, float r, float tx, float tz, float tr, int phase, int state, float timer, float dps);
    void setMarker(float x, float z) { hasMarker = true; markerX = x; markerZ = z; }
    void clearMarker() { hasMarker = false; }
    float markerDistance(const Vec3& from) const { return hasMarker ? std::hypot(markerX - from.x, markerZ - from.z) : 0.0f; }
    // rota do aviao (mapa grande)
    const Vec3& planeRouteStart() const { return planeStart_; }
    const Vec3& planeRouteEnd() const { return planeEnd_; }

    Phase phase = Phase::Plane;
    // aviao
    Vec3 planePos; float planeYaw = 0.0f, propAngle = 0.0f;
    // jogador fora do chao (queda livre / paraquedas)
    Vec3 airPos; Vec3 airVel; float airYaw = 0.0f, canopy = 0.0f;
    // estado
    float health = 100.0f, armor = 0.0f, damageFlash = 0.0f, hitMarker = 0.0f;
    int kills = 0, alive = 1, medkits = 1;
    int weapon[2] = {kPistol, kNoWeapon}, mag[2] = {12, 0}, current = 0, reserve = 36;
    int scopeSel = 0;   // 0 ponto vermelho, 1 = 2x, 2 = 4x (a AWM sempre usa a propria luneta)
    bool crouching = false, prone = false, scoped = false;
    int stance = 0;   // 0 em pe, 1 agachado, 2 deitado (a troca passa por todos os niveis)
    std::vector<LootItem> loot;
    std::vector<Tracer> tracers;
    std::vector<FeedLine> feed;
    int nearLoot = -1;
    bool firedNow = false, reloadNow = false;
    float planeProgress() const;  // 0..1 ao longo da rota

    // ---- bots / combate
    std::vector<Bot> bots;
    std::vector<DamagePop> pops;
    bool botsEnabled = true, botRespawn = true, botsFrozen = false;   // botsFrozen: bots parados (so animacao) - para testes/capturas
    float botDamageScale = 0.22f;      // dano dos bots = dano da arma x isto (dificuldade)
    float hitMarkerHead = 0.0f;        // > 0: ultimo acerto foi na cabeca (mesmo tempo de hitMarker)
    bool hitKill = false;              // o ultimo acerto eliminou o bot
    float hurtHeading = 0.0f, hurtT = 0.0f;   // direcao (0 = norte, + leste) de quem atirou em voce
    float aimAssist = 0.85f;           // forca fixa do puxao (nao e ajuste do jogador; so os testes mudam)
    int assistLockDbg() const { return assistLock_; }
    bool sprinting = false;            // correndo (botao CORRER)
    bool crosshairRed = false;         // ha bot perto da mira (a mira fica vermelha)
    int headshots = 0, botCount = 6;
    float assistYaw = 0.0f, assistPitch = 0.0f;   // puxao da mira neste quadro (rad): somar ao yaw/pitch da camera
    bool assistActive = false;
    void spawnBots(const Vec3& around, const World& world, int count = 6);
    // ---- online: os outros jogadores sao Bot com remote=true (acertos viram NetHit; a vida real vem do servidor)
    struct NetHit { int netId, dmg, weapon; bool head; };
    bool online = false;
    float respawnDelay = 1.2f;             // espera para renascer (online: 3,4 s)
    std::vector<NetHit> netHits;           // acertos a relatar ao servidor
    void beginOnline(const World& world, int w0, int w1, Player& player, uint32_t seed, bool csMode = false);
    Bot* remoteBot(int netId, bool create);
    void applyServerDamage(float newHealth, const std::string& attackerName);
    int botsAlive() const;
    int activeScope() const;           // kScopeNone se nao estiver mirando
    bool sniper() const { return currentWeapon() == kAwm; }
    float deadTime() const { return deadT_; }
    float playerTop() const { return prone ? 0.6f : (crouching ? 1.3f : 1.8f); }

    int currentWeapon() const { return weapon[current]; }
    bool reloading() const { return reloadT_ >= 0.0f; }
    float altitudeAboveGround(const World& w) const;
    const Vec3& playerPosition(const Player& p) const { return phase == Phase::Playing || phase == Phase::Dead ? p.pos : airPos; }
    AnimInput animInput(const Player& p) const;
    float playerYaw(const Player& p) const { return phase == Phase::Playing || phase == Phase::Dead ? p.yaw : airYaw; }
    void say(const std::string& s) { feed.push_back({s, 4.5f}); if (feed.size() > 4) feed.erase(feed.begin()); }
    void takeDamage(float d, int attacker = -1);

private:
    void leavePlane(const Vec3& camForward);
    void updateBots(float dt, Player& player, const World& world);
    void botShoot(Bot& b, const Vec3& eye, const Vec3& chest, float dist, Player& player, const World& world);
    void respawnBot(Bot& b, const Vec3& around, const World& world, float minD, float maxD);
    void respawnPlayer(Player& player, const World& world);
    bool findAssistTarget(const Vec3& camPos, const Vec3& fwd, const World& world, int& idx, float& ang, Vec3& dirToChest) const;
    bool computeAssist(float dt, const Vec3& camPos, const Vec3& fwd, Vec3& outDir, const World& world);
    bool shootBots(const Vec3& origin, const Vec3& dir, float range, float wallDist, const WeaponDef& wd, Vec3& endPoint);
    bool validSpot(const World& world, float x, float z) const;
    void startZone(const World& world);
    void updateZone(float dt, Player& player, const World& world);
    void playing(float dt, const TouchState& in, float camYaw, const Vec3& camPos, const Vec3& camForward, const Vec3& muzzle, Player& player, const World& world);
    Vec3 planeStart_, planeEnd_;
    int stanceGoal_ = 0; float stanceTimer_ = 0.0f;
    float fireHeldT_ = 0.0f, deadT_ = 0.0f;
    bool sprintAuto_ = false;   // corrida automatica para frente (sem analogico)
    int assistLock_ = -1;       // bot travado pela mira assistida enquanto o tiro esta apertado
    float planeT_ = 0.0f, cooldown_ = 0.0f, reloadT_ = -1.0f, aimTimer_ = 0.0f, freefallT_ = 0.0f, speed_ = 0.0f, vy_ = 0.0f;
    bool grounded_ = true, swimming_ = false;
    Vec3 lastPos_;
    uint32_t rng_ = 99991u;
    float rnd() { rng_ = rng_ * 1664525u + 1013904223u; return float(rng_ >> 8) / 16777216.0f; }
};

}  // namespace br
