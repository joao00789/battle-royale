#pragma once
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <vector>
#include "math/Math.h"

namespace br {

// Cliente de rede do RUFIRE (UDP, protocolo em server/PROTOCOLO.md). Sem GL. Soquete nao-bloqueante (POSIX/Android).
struct NetPlayer {
    int id = 0;
    std::string name;
    Vec3 pos, target;            // pos = posicao suavizada para desenhar; target = ultima posicao recebida
    float yaw = 0.0f, targetYaw = 0.0f, speed = 0.0f, vy = 0.0f;
    int flags = 0, weapon = -1, health = 100, kills = 0;
    bool alive = true, seen = false;
    float lastSeen = 0.0f;       // segundos desde o ultimo pacote com este jogador
};

struct NetEvent {
    enum Type { Damage, Kill, ShotFx, Joined, Left, Zone, Kicked } type = Damage;
    int a = 0;                   // Damage: atacante | Kill: matador | ShotFx: atirador | Joined/Left: id
    int b = 0;                   // Damage: vida nova | Kill: vitima
    int dmg = 0, head = 0, weapon = 0;
    Vec3 p0, p1;                 // ShotFx: origem e ponto final
    // Zone: circulo atual (p0.x,p0.z,r0) e alvo (p1.x,p1.z,r1)
    float r0 = 0, r1 = 0, timer = 0, dps = 0;
    int zonePhase = 0, zoneState = 0;
    std::string text;            // Kicked: motivo
};

struct NetSelf {
    Vec3 pos; float yaw = 0.0f, speed = 0.0f, vy = 0.0f;
    bool crouch = false, prone = false, swim = false, aiming = false, grounded = true, sprint = false;
    int weapon = -1;
};

class NetClient {
public:
    enum class State { Idle, Connecting, Connected, Failed };
    enum Fail { kNone = 0, kFull = 1, kVersion = 2, kTimeout = 3, kResolve = 4, kSocket = 5 };
    ~NetClient() { close(); }

    bool connect(const std::string& host, int port, const std::string& name, const std::string& guestId = "", int mode = 0);
    void disconnect();                                                           // avisa o servidor (BYE) e fecha
    void update(float dt);                                                       // chamar todo quadro

    State state() const { return state_; }
    int failReason() const { return fail_; }
    int myId() const { return myId_; }
    uint32_t seed() const { return seed_; }
    int maxPlayers() const { return maxPlayers_; }
    int pingMs() const { return pingMs_; }
    int mySnapshotKills() const { return myKills_; }

    void sendState(const NetSelf& s);                                           // limitado a ~20 Hz
    void sendHit(int targetId, int dmg, bool head, int weapon);
    void sendShot(int weapon, const Vec3& from, const Vec3& to);
    void sendRespawn();
    void sendHeal(int health);

    std::vector<NetPlayer*> players();                                          // jogadores remotos conhecidos (sem voce)
    NetPlayer* player(int id);
    std::string nameOf(int id) const;                                           // ultimo nome conhecido (mesmo de quem ja saiu)
    bool pollEvent(NetEvent& e);
    uint64_t packetsIn() const { return pktIn_; }
    uint64_t packetsOut() const { return pktOut_; }

private:
    void close();
    void sendRaw(uint8_t type, const void* body, size_t len);
    void handle(const uint8_t* b, size_t n);
    void markEvent(int ev, bool& dup);

    State state_ = State::Idle;
    int fd_ = -1, fail_ = kNone, myId_ = 0, maxPlayers_ = 0, pingMs_ = -1, myKills_ = 0;
    uint32_t token_ = 0, seed_ = 0;
    uint8_t addr_[16] = {};            // sockaddr_in (opaco)
    std::string name_, guestId_; int mode_ = 0;
    float clock_ = 0.0f, helloT_ = 0.0f, connectT_ = 0.0f, sinceRx_ = 0.0f, stateT_ = 0.0f, pingT_ = 0.0f;
    uint16_t seq_ = 0;
    std::map<int, NetPlayer> players_;
    std::map<int, std::string> names_, knownNames_;
    std::deque<NetEvent> events_;
    std::deque<int> seenEv_;
    uint64_t pktIn_ = 0, pktOut_ = 0;
};

}  // namespace br
