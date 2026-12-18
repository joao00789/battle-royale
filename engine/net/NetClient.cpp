#include "net/NetClient.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace br {

namespace {
constexpr uint8_t kVer = 2;   // v2: HELLO leva guestId+modo; servidor manda ZONE e KICK
enum { C_HELLO = 1, C_STATE, C_HIT, C_PING, C_BYE, C_RESPAWN, C_HEAL, C_SHOT };
enum { S_WELCOME = 101, S_SNAPSHOT, S_ROSTER, S_DAMAGE, S_KILL, S_PONG, S_REJECT, S_SHOT_FX, S_ZONE, S_KICK };

template <class T> void put(std::vector<uint8_t>& v, T x) { const uint8_t* p = reinterpret_cast<const uint8_t*>(&x); v.insert(v.end(), p, p + sizeof(T)); }
template <class T> T get(const uint8_t* b) { T x; std::memcpy(&x, b, sizeof(T)); return x; }
}  // namespace

bool NetClient::connect(const std::string& host, int port, const std::string& name, const std::string& guestId, int mode) {
    close();
    players_.clear(); names_.clear(); knownNames_.clear(); events_.clear(); seenEv_.clear();
    name_ = name.substr(0, 16);
    guestId_ = guestId.substr(0, 64);
    mode_ = mode;
    fail_ = kNone; myId_ = 0; token_ = 0; pingMs_ = -1; clock_ = 0.0f; helloT_ = 0.0f; connectT_ = 0.0f; sinceRx_ = 0.0f; stateT_ = 0.0f; pingT_ = 0.0f;
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_INET; hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &res) != 0 || !res) { state_ = State::Failed; fail_ = kResolve; return false; }
    std::memcpy(addr_, res->ai_addr, std::min<size_t>(sizeof addr_, res->ai_addrlen));
    freeaddrinfo(res);
    fd_ = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (fd_ < 0) { state_ = State::Failed; fail_ = kSocket; return false; }
    int fl = fcntl(fd_, F_GETFL, 0);
    fcntl(fd_, F_SETFL, fl | O_NONBLOCK);
    state_ = State::Connecting;
    return true;
}

void NetClient::close() {
    if (fd_ >= 0) { ::close(fd_); fd_ = -1; }
}

void NetClient::disconnect() {
    if (fd_ >= 0 && state_ == State::Connected) { sendRaw(C_BYE, nullptr, 0); }
    close();
    state_ = State::Idle;
    players_.clear();
}

void NetClient::sendRaw(uint8_t type, const void* body, size_t len) {
    if (fd_ < 0) return;
    uint8_t buf[200];
    if (len + 8 > sizeof buf) return;
    buf[0] = 'R'; buf[1] = 'F'; buf[2] = kVer; buf[3] = type;
    std::memcpy(buf + 4, &token_, 4);
    if (len) std::memcpy(buf + 8, body, len);
    ::sendto(fd_, buf, len + 8, 0, reinterpret_cast<const sockaddr*>(addr_), sizeof(sockaddr_in));
    ++pktOut_;
}

void NetClient::sendState(const NetSelf& s) {
    if (state_ != State::Connected || stateT_ < 0.05f) return;
    stateT_ = 0.0f;
    std::vector<uint8_t> v;
    put<uint16_t>(v, seq_++); put<float>(v, s.pos.x); put<float>(v, s.pos.y); put<float>(v, s.pos.z); put<float>(v, s.yaw);
    uint8_t fl = (s.crouch ? 1 : 0) | (s.prone ? 2 : 0) | (s.swim ? 4 : 0) | (s.aiming ? 8 : 0) | (s.grounded ? 16 : 0) | (s.sprint ? 32 : 0);
    put<uint8_t>(v, fl);
    put<uint8_t>(v, uint8_t(std::min(255.0f, std::max(0.0f, s.speed * 10.0f))));
    put<int8_t>(v, int8_t(std::min(127.0f, std::max(-127.0f, s.vy * 8.0f))));
    put<int8_t>(v, int8_t(s.weapon));
    sendRaw(C_STATE, v.data(), v.size());
}

void NetClient::sendHit(int targetId, int dmg, bool head, int weapon) {
    if (state_ != State::Connected) return;
    std::vector<uint8_t> v;
    put<uint8_t>(v, uint8_t(targetId)); put<uint16_t>(v, uint16_t(std::max(0, dmg))); put<uint8_t>(v, head ? 1 : 0); put<uint8_t>(v, uint8_t(weapon));
    sendRaw(C_HIT, v.data(), v.size());
}

void NetClient::sendShot(int weapon, const Vec3& a, const Vec3& b) {
    if (state_ != State::Connected) return;
    std::vector<uint8_t> v;
    put<uint8_t>(v, uint8_t(weapon));
    put<float>(v, a.x); put<float>(v, a.y); put<float>(v, a.z); put<float>(v, b.x); put<float>(v, b.y); put<float>(v, b.z);
    sendRaw(C_SHOT, v.data(), v.size());
}

void NetClient::sendRespawn() { if (state_ == State::Connected) sendRaw(C_RESPAWN, nullptr, 0); }
void NetClient::sendHeal(int h) { if (state_ == State::Connected) { uint8_t b = uint8_t(std::min(100, std::max(0, h))); sendRaw(C_HEAL, &b, 1); } }

void NetClient::markEvent(int ev, bool& dup) {
    dup = std::find(seenEv_.begin(), seenEv_.end(), ev) != seenEv_.end();
    if (!dup) { seenEv_.push_back(ev); if (seenEv_.size() > 64) seenEv_.pop_front(); }
}

void NetClient::handle(const uint8_t* b, size_t n) {
    if (n < 8 || b[0] != 'R' || b[1] != 'F') return;
    const uint8_t type = b[3];
    const uint32_t tok = get<uint32_t>(b + 4);
    ++pktIn_;
    if (type == S_REJECT) { if (n >= 9) { state_ = State::Failed; fail_ = b[8] == 2 ? kVersion : kFull; } return; }
    if (type == S_WELCOME) {
        if (n < 14 || state_ != State::Connecting) return;
        myId_ = b[8]; maxPlayers_ = b[9]; seed_ = get<uint32_t>(b + 10); token_ = tok;
        state_ = State::Connected; sinceRx_ = 0.0f;
        return;
    }
    if (state_ != State::Connected || tok != token_) return;
    sinceRx_ = 0.0f;
    switch (type) {
        case S_SNAPSHOT: {
            if (n < 11) return;
            int cnt = b[10];
            if (n < size_t(11 + cnt * 24)) return;
            for (int i = 0; i < cnt; ++i) {
                const uint8_t* q = b + 11 + i * 24;
                int id = q[0];
                if (id == myId_) { myKills_ = q[3]; continue; }
                NetPlayer& p = players_[id];
                bool first = !p.seen;
                p.id = id; p.flags = q[1] & 0x7F; p.alive = (q[1] & 0x80) != 0; p.health = q[2]; p.kills = q[3];
                p.target = Vec3(get<float>(q + 4), get<float>(q + 8), get<float>(q + 12)); p.targetYaw = get<float>(q + 16);
                p.speed = q[20] / 10.0f; p.vy = float(int8_t(q[21])) / 8.0f; p.weapon = int8_t(q[22]);
                p.lastSeen = 0.0f;
                if (first || length(p.target - p.pos) > 8.0f) { p.pos = p.target; p.yaw = p.targetYaw; }
                p.seen = true;
                auto it = names_.find(id);
                if (it != names_.end()) p.name = it->second;
            }
            break;
        }
        case S_ROSTER: {
            if (n < 9) return;
            int cnt = b[8]; size_t o = 9;
            std::map<int, std::string> now;
            for (int i = 0; i < cnt && o + 2 <= n; ++i) {
                int id = b[o], nl = b[o + 1]; o += 2;
                if (o + size_t(nl) > n) break;
                now[id] = std::string(reinterpret_cast<const char*>(b + o), size_t(nl)); o += size_t(nl);
            }
            for (auto& kv : now) if (kv.first != myId_ && !names_.count(kv.first)) { NetEvent e; e.type = NetEvent::Joined; e.a = kv.first; events_.push_back(e); }
            for (auto& kv : names_) if (kv.first != myId_ && !now.count(kv.first)) { NetEvent e; e.type = NetEvent::Left; e.a = kv.first; events_.push_back(e); players_.erase(kv.first); }
            names_ = now;
            for (auto& kv : now) knownNames_[kv.first] = kv.second;
            for (auto& kv : players_) { auto it = names_.find(kv.first); if (it != names_.end()) kv.second.name = it->second; }
            break;
        }
        case S_DAMAGE: {
            if (n < 15) return;
            bool dup; markEvent(get<uint16_t>(b + 8), dup); if (dup) return;
            NetEvent e; e.type = NetEvent::Damage; e.a = b[10]; e.dmg = get<uint16_t>(b + 11); e.b = b[13]; e.head = b[14];
            events_.push_back(e);
            break;
        }
        case S_KILL: {
            if (n < 14) return;
            bool dup; markEvent(get<uint16_t>(b + 8), dup); if (dup) return;
            NetEvent e; e.type = NetEvent::Kill; e.a = b[10]; e.b = b[11]; e.head = b[12]; e.weapon = b[13];
            events_.push_back(e);
            break;
        }
        case S_PONG: {
            if (n < 12) return;
            uint32_t t = get<uint32_t>(b + 8);
            int ms = int((uint32_t(clock_ * 1000.0f) - t));
            pingMs_ = pingMs_ < 0 ? ms : (pingMs_ * 3 + ms) / 4;
            break;
        }
        case S_SHOT_FX: {
            if (n < 8 + 26) return;
            NetEvent e; e.type = NetEvent::ShotFx; e.a = b[8]; e.weapon = b[9];
            e.p0 = Vec3(get<float>(b + 10), get<float>(b + 14), get<float>(b + 18)); e.p1 = Vec3(get<float>(b + 22), get<float>(b + 26), get<float>(b + 30));
            events_.push_back(e);
            break;
        }
        case S_ZONE: {
            if (n < 8 + 28) return;
            NetEvent e; e.type = NetEvent::Zone;
            e.p0 = Vec3(get<float>(b + 8), 0, get<float>(b + 12)); e.r0 = get<float>(b + 16);
            e.p1 = Vec3(get<float>(b + 20), 0, get<float>(b + 24)); e.r1 = get<float>(b + 28);
            if (n >= 8 + 36) { e.zonePhase = b[32]; e.zoneState = b[33]; e.timer = float(get<uint16_t>(b + 34)); e.dps = float(b[36]); }
            events_.push_back(e);
            break;
        }
        case S_KICK: {
            NetEvent e; e.type = NetEvent::Kicked;
            if (n > 9) e.text = std::string(reinterpret_cast<const char*>(b + 9), std::min<size_t>(b[8], n - 9));
            events_.push_back(e);
            state_ = State::Failed; fail_ = kFull;
            break;
        }
        default: break;
    }
}

void NetClient::update(float dt) {
    if (fd_ < 0) return;
    clock_ += dt; stateT_ += dt;
    uint8_t buf[512];
    for (int i = 0; i < 64; ++i) {
        sockaddr_in from{}; socklen_t fl = sizeof from;
        ssize_t n = ::recvfrom(fd_, buf, sizeof buf, 0, reinterpret_cast<sockaddr*>(&from), &fl);
        if (n < 0) break;   // EWOULDBLOCK: acabou
        const sockaddr_in* srv = reinterpret_cast<const sockaddr_in*>(addr_);
        if (from.sin_addr.s_addr != srv->sin_addr.s_addr || from.sin_port != srv->sin_port) continue;   // so aceita o servidor
        handle(buf, size_t(n));
    }
    if (state_ == State::Connecting) {
        connectT_ += dt; helloT_ -= dt;
        if (helloT_ <= 0.0f) {
            helloT_ = 0.5f;
            std::vector<uint8_t> v;
            put<uint8_t>(v, uint8_t(name_.size())); v.insert(v.end(), name_.begin(), name_.end());
            put<uint8_t>(v, uint8_t(guestId_.size())); v.insert(v.end(), guestId_.begin(), guestId_.end());
            put<uint8_t>(v, uint8_t(mode_));
            sendRaw(C_HELLO, v.data(), v.size());
        }
        if (connectT_ > 5.0f) { state_ = State::Failed; fail_ = kTimeout; }
    } else if (state_ == State::Connected) {
        sinceRx_ += dt; pingT_ -= dt;
        if (pingT_ <= 0.0f) { pingT_ = 2.0f; uint32_t t = uint32_t(clock_ * 1000.0f); sendRaw(C_PING, &t, 4); }
        if (sinceRx_ > 8.0f) { state_ = State::Failed; fail_ = kTimeout; }
        const float k = 1.0f - std::exp(-14.0f * dt);
        for (auto it = players_.begin(); it != players_.end();) {
            NetPlayer& p = it->second;
            p.lastSeen += dt;
            p.pos = p.pos + (p.target - p.pos) * k;
            float dy = p.targetYaw - p.yaw; while (dy > 3.14159265f) dy -= 6.2831853f; while (dy < -3.14159265f) dy += 6.2831853f;
            p.yaw += dy * k;
            if (p.lastSeen > 4.0f) it = players_.erase(it); else ++it;
        }
    }
}

std::vector<NetPlayer*> NetClient::players() {
    std::vector<NetPlayer*> v;
    for (auto& kv : players_) v.push_back(&kv.second);
    return v;
}

NetPlayer* NetClient::player(int id) { auto it = players_.find(id); return it == players_.end() ? nullptr : &it->second; }

std::string NetClient::nameOf(int id) const {
    auto it = knownNames_.find(id);
    return it != knownNames_.end() && !it->second.empty() ? it->second : std::string("Jogador ") + std::to_string(id);
}

bool NetClient::pollEvent(NetEvent& e) {
    if (events_.empty()) return false;
    e = events_.front(); events_.pop_front();
    return true;
}

}  // namespace br
