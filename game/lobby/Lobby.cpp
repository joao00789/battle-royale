#include "lobby/Lobby.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include "gameplay/Match.h"

namespace br {

namespace {
const Color kWhite{1, 1, 1, 1};
const Color kDark{0.04f, 0.05f, 0.11f, 0.80f};
const Color kDarkSolid{0.05f, 0.06f, 0.13f, 0.97f};
const Color kGold{1.0f, 0.82f, 0.18f, 1};
std::string num(int v) { char b[32]; std::snprintf(b, sizeof b, "%d", v); return b; }
float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
}  // namespace

// ---------------------------------------------------------------- layout
void Lobby::buildHits() {
    hits_.clear();
    auto add = [&](R r, int id) { hits_.push_back({r, id}); };
    add(rectL(0, 10, 390, 80), bProfile);
    add(rectL(400, 14, 370, 62), bCurrency);
    add(rectL(780, 20, 48, 50), bPlus);
    static const float tx[5] = {1320, 1398, 1477, 1554, 1628};
    static const int tid[5] = {bCalendar, bGift, bFriends, bGear, bStats};
    for (int i = 0; i < 5; ++i) add(rectR(tx[i] - 31, 14, 62, 62), tid[i]);
    add(rectL(14, 115, 371, 147), bBanner);
    add(rectL(14, 288, 170, 70), bShop); add(rectL(14, 373, 185, 70), bPass); add(rectL(14, 458, 205, 70), bMissions); add(rectL(14, 543, 205, 70), bEvents);
    add(rectL(14, 760, 404, 60), bChat);
    static const float bx[5] = {125, 350, 582, 870, 1115};
    static const int bid[4] = {bVault, bWeapons, bCharacter, bLab};
    for (int i = 0; i < 4; ++i) add(rectL(bx[i], 848, bx[i + 1] - bx[i], 64), bid[i]);
    add(rectR(1568, 665, 90, 90), bModeFriends);
    add(rectR(1258, 665, 310, 90), bMode);
    add(rectR(1218, 790, 116, 105), bGiftSmall);
    add(rectR(1345, 772, 313, 128), bPlay);
}

Lobby::R Lobby::panelRect() const {
    if (panel_ == kCharacter) return {W_ * 0.60f, H_ * 0.10f, W_ * 0.38f, H_ * 0.70f};
    if (panel_ == kProfile) return {W_ * 0.02f, H_ * 0.05f, W_ * 0.96f, H_ * 0.90f};   // pagina de perfil (menu + personagem + cartao)
    if (panel_ == kRank) return {W_ * 0.06f, H_ * 0.06f, W_ * 0.88f, H_ * 0.88f};      // pagina de patente BR/CS
    return {W_ * 0.13f, H_ * 0.09f, W_ * 0.74f, H_ * 0.80f};
}
Lobby::R Lobby::profMenuRect(int i) const {
    R pr = panelRect();
    return {pr.x + 16 * u_, pr.y + 96 * u_ + float(i) * 74 * u_, 300 * u_, 62 * u_};
}
Lobby::R Lobby::rankTabRect(int i) const {
    R pr = panelRect();
    return {pr.x + 26 * u_ + float(i) * 300 * u_, pr.y + 18 * u_, 280 * u_, 54 * u_};
}
Lobby::R Lobby::rankClaimRect() const {
    R pr = panelRect();
    return {pr.x + pr.w - 330 * u_, pr.y + pr.h - 92 * u_, 290 * u_, 64 * u_};
}
Lobby::R Lobby::closeRect() const { R p = panelRect(); return {p.x + p.w - 56 * u_, p.y + 10 * u_, 46 * u_, 46 * u_}; }
Lobby::R Lobby::weaponCard(int i) const {
    R p = panelRect(); float gap = 14 * u_, cw = (p.w - 5 * gap) / 4.0f;
    return {p.x + gap + float(i) * (cw + gap), p.y + 84 * u_, cw, p.h * 0.52f};
}
Lobby::R Lobby::slotRect(int s) const {
    R p = panelRect(); float y = p.y + 84 * u_ + p.h * 0.52f + 24 * u_;
    return {p.x + 14 * u_ + float(s) * (p.w * 0.30f + 14 * u_), y, p.w * 0.30f, 92 * u_};
}
Lobby::R Lobby::clearRect() const { R s = slotRect(1); return {s.x + s.w + 14 * u_, s.y + 20 * u_, 150 * u_, 52 * u_}; }
Lobby::R Lobby::emoteRect(int i) const { R p = panelRect(); return {p.x + 20 * u_, p.y + 150 * u_ + float(i) * 78 * u_, p.w - 40 * u_, 62 * u_}; }

void Lobby::anchor(float& feetX, float& feetY, float& pxPerMeter) const {
    // fundo em modo "cover" (1672 x 941); a plataforma da imagem fica em (832, 748)
    float s = std::max(W_ / 1672.0f, H_ / 941.0f);
    float offX = (W_ - 1672.0f * s) * 0.5f, offY = (H_ - 941.0f * s) * 0.5f;
    feetX = offX + 832.0f * s;
    feetY = offY + 748.0f * s;
    pxPerMeter = 600.0f * s / 1.8f;
}

void Lobby::update(float dt) {
    time_ += dt;
    noticeT_ = std::max(0.0f, noticeT_ - dt);
    if (snow_.empty()) {
        uint32_t r = 12345u;
        auto rnd = [&]() { r = r * 1664525u + 1013904223u; return float(r >> 8) / 16777216.0f; };
        for (int i = 0; i < 70; ++i) snow_.push_back({rnd(), rnd(), 0.03f + 0.05f * rnd(), 1.0f + 2.2f * rnd(), rnd() * 6.28f});
    }
    for (Flake& f : snow_) { f.y += f.v * dt; f.x += std::sin(time_ * 0.6f + f.ph) * 0.004f * dt * 60.0f * 0.2f; if (f.y > 1.05f) { f.y = -0.05f; } if (f.x > 1.05f) f.x = -0.05f; if (f.x < -0.05f) f.x = 1.05f; }
}

// ---------------------------------------------------------------- toques
int Lobby::tap(float x, float y, Profile& prof) {
    if (hits_.empty()) buildHits();
    if (panel_ != kPanelNone) {
        R pr = panelRect();
        if (closeRect().in(x, y) || !pr.in(x, y)) { panel_ = kPanelNone; return kLobbyNone; }
        if (panel_ == kWeapons) {
            for (int i = 0; i < 4; ++i) if (weaponCard(i).in(x, y)) {
                int other = 1 - selSlot_;
                if (prof.loadout[other] == i) prof.loadout[other] = prof.loadout[selSlot_];   // troca de lugar
                prof.loadout[selSlot_] = i;
                if (prof.loadout[0] < 0) prof.loadout[0] = prof.loadout[1] >= 0 ? prof.loadout[1] : 1;
                prof.save();
            }
            for (int s = 0; s < 2; ++s) if (slotRect(s).in(x, y)) selSlot_ = s;
            if (clearRect().in(x, y)) { prof.loadout[1] = -1; selSlot_ = 0; prof.save(); }
        } else if (panel_ == kProfile) {
            for (int i = 0; i < 7; ++i) if (profMenuRect(i).in(x, y)) profTab_ = i;
            R pr = panelRect();
            if (profTab_ == 2) {   // Funcao: conta, nome, frase, Google
                R nameR{pr.x + 360 * u_, pr.y + 300 * u_, 420 * u_, 58 * u_};
                R phraseR{pr.x + 360 * u_, pr.y + 378 * u_, 420 * u_, 58 * u_};
                R googleR{pr.x + 360 * u_, pr.y + 456 * u_, 420 * u_, 58 * u_};
                static const char* names[] = {"Jogador RUFIRE", "Coringa B13", "Lobo Solitário", "Mestre da Mira", "Rei da Zona", "Sombra Ninja"};
                static const char* phrases[] = {"Sem medo, só mira.", "A zona não me pega.", "Um tiro, um abate.", "Rumo ao Imortal!", "Jogo limpo, mira firme."};
                if (nameR.in(x, y)) {
                    int cur = -1; for (int i = 0; i < 6; ++i) if (prof.name == names[i]) cur = i;
                    prof.name = names[(cur + 1) % 6]; prof.save();
                }
                if (phraseR.in(x, y)) {
                    int cur = -1; for (int i = 0; i < 5; ++i) if (prof.phrase == phrases[i]) cur = i;
                    prof.phrase = phrases[(cur + 1) % 5]; prof.save();
                }
                if (googleR.in(x, y)) {
                    std::string err;
                    if (account_.beginGoogleLink(prof, err)) showNotice("Abrindo login com Google...");
                    else showNotice(err);
                }
            }
            if (profTab_ == 6) {   // Lista de desejos: marca/desmarca
                for (int i = 0; i < 6; ++i) {
                    R r{pr.x + 360 * u_, pr.y + 150 * u_ + float(i) * 72 * u_, 560 * u_, 60 * u_};
                    if (r.in(x, y)) { prof.wishlist ^= (1 << i); prof.save(); }
                }
            }
        } else if (panel_ == kRank) {
            for (int i = 0; i < 2; ++i) if (rankTabRect(i).in(x, y)) rankTab_ = i;
            if (rankClaimRect().in(x, y)) {
                int pts = rankTab_ == 0 ? prof.brPoints : prof.csPoints;
                int& claimed = rankTab_ == 0 ? prof.claimedBr : prof.claimedCs;
                int got = 0;
                for (int i = 0; i < kRankRewardCount; ++i)
                    if (pts >= kRankRewardPoints[i] && !(claimed & (1 << i))) { claimed |= (1 << i); got += kRankRewardCoins[i]; }
                if (got > 0) { prof.coins += got; prof.save(); showNotice("Recompensa resgatada: +" + num(got) + " moedas"); }
                else showNotice("Nenhuma recompensa para resgatar ainda");
            }
        } else if (panel_ == kCharacter) {
            for (int i = 0; i < 3; ++i) if (emoteRect(i).in(x, y)) { emote_ = i == 0 ? 1 : (i == 1 ? 2 : 0); emoteSel_ = i; }
        }
        return kLobbyNone;
    }
    for (const Hit& h : hits_) {
        if (!h.r.in(x, y)) continue;
        switch (h.id) {
            case bPlay: return kLobbyPlay;
            case bGear: return kLobbySettings;
            case bProfile: panel_ = kProfile; break;
            case bStats: panel_ = kRank; rankTab_ = Profile::isCs(prof.mode) ? 1 : 0; break;
            case bCurrency: case bPlus: case bShop: panel_ = kShop; break;
            case bCalendar: panel_ = kCalendar; break;
            case bGift: case bGiftSmall: panel_ = kGifts; break;
            case bFriends: case bModeFriends: panel_ = kFriends; break;
            case bBanner: case bEvents: panel_ = kEvents; break;
            case bPass: panel_ = kPass; break;
            case bMissions: panel_ = kMissions; break;
            case bVault: panel_ = kVault; break;
            case bWeapons: panel_ = kWeapons; selSlot_ = 0; break;
            case bCharacter: panel_ = kCharacter; break;
            case bLab: panel_ = kLab; break;
            case bMode: prof.mode = (prof.mode + 1) % Profile::kModes; prof.save(); break;
            default: break;
        }
        return kLobbyNone;
    }
    return kLobbyNone;
}

// ---------------------------------------------------------------- desenho
void Lobby::drawBackground(UiRenderer& ui) {
    float s = std::max(W_ / 1672.0f, H_ / 941.0f);
    float bw = 1672.0f * s, bh = 941.0f * s;
    ui.image(0, (W_ - bw) * 0.5f, (H_ - bh) * 0.5f, bw, bh, 0, 0, 1, 1, kWhite);
    float fx, fy, ppm; anchor(fx, fy, ppm);
    ui.rrect(fx - 0.80f * ppm, fy - 0.20f * ppm, 1.6f * ppm, 0.40f * ppm, 0.20f * ppm, Color{0, 0, 0, 0.12f});
    ui.rrect(fx - 0.52f * ppm, fy - 0.12f * ppm, 1.04f * ppm, 0.24f * ppm, 0.12f * ppm, Color{0, 0, 0, 0.18f});
}

void Lobby::panelBox(UiRenderer& ui, const R& r, const char* title) {
    ui.rrect(r.x - 4 * u_, r.y - 4 * u_, r.w + 8 * u_, r.h + 8 * u_, 26 * u_, Color{0, 0, 0, 0.45f});
    ui.rrect(r.x, r.y, r.w, r.h, 22 * u_, kDarkSolid);
    ui.rrect(r.x, r.y, r.w, 70 * u_, 22 * u_, Color{0.14f, 0.16f, 0.30f, 0.9f});
    ui.rrect(r.x, r.y, r.w, r.h, 22 * u_, Color{0.45f, 0.55f, 1.0f, 0.45f}, 2.0f * u_);
    ui.text(r.x + 26 * u_, r.y + 17 * u_, 38 * u_, title, kWhite, 0);
    R c = closeRect();
    ui.rrect(c.x, c.y, c.w, c.h, 12 * u_, Color{0.85f, 0.2f, 0.22f, 1});
    ui.text(c.x + c.w * 0.5f, c.y + c.h * 0.5f - 15 * u_, 30 * u_, "X", kWhite, 1, false);
}

void Lobby::soon(UiRenderer& ui, const R& pr, const char* l1, const char* l2) {
    ui.icon(kIcLock, pr.x + pr.w * 0.5f, pr.y + pr.h * 0.40f, 120 * u_, Color{1, 1, 1, 0.55f});
    ui.text(pr.x + pr.w * 0.5f, pr.y + pr.h * 0.58f, 42 * u_, l1, kWhite, 1);
    ui.text(pr.x + pr.w * 0.5f, pr.y + pr.h * 0.58f + 56 * u_, 26 * u_, l2, Color{1, 1, 1, 0.7f}, 1);
}

void Lobby::drawPanel(UiRenderer& ui, const Profile& prof) {
    if (panel_ == kProfile) { drawProfilePage(ui, prof); return; }
    if (panel_ == kRank) { drawRankPage(ui, prof); return; }
    R pr = panelRect();
    static const char* titles[kPanelCount] = {"", "LOJA", "PASSE", "MISSÕES", "EVENTOS", "COFRE", "ARMAS", "PERSONAGEM", "LAB", "PERFIL", "AMIGOS", "PRESENTES", "LOGIN DIÁRIO", "PATENTE"};
    panelBox(ui, pr, titles[panel_]);
    const float px = pr.x, py = pr.y + 70 * u_;
    switch (panel_) {
        case kProfile: {
            ui.disc(px + 120 * u_, py + 130 * u_, 70 * u_, Color{1, 1, 1, 0.9f}, 0.06f);
            ui.disc(px + 120 * u_, py + 130 * u_, 66 * u_, Color{0.12f, 0.14f, 0.25f, 1});
            ui.icon(kIcUser, px + 120 * u_, py + 130 * u_, 90 * u_, kWhite);
            ui.text(px + 220 * u_, py + 70 * u_, 40 * u_, prof.name, kWhite, 0);
            ui.text(px + 220 * u_, py + 120 * u_, 28 * u_, "Nível " + num(prof.level()), Color{1, 1, 1, 0.8f}, 0);
            ui.rrect(px + 220 * u_, py + 164 * u_, 330 * u_, 18 * u_, 9 * u_, Color{1, 1, 1, 0.15f});
            ui.rrect(px + 220 * u_, py + 164 * u_, std::max(18.0f * u_, 330 * u_ * prof.levelProgress()), 18 * u_, 9 * u_, kGold);
            ui.text(px + 560 * u_, py + 162 * u_, 22 * u_, num(prof.xp % 100) + " / 100 XP", Color{1, 1, 1, 0.7f}, 0);
            struct S { const char* l; std::string v; };
            float kd = prof.deaths > 0 ? float(prof.kills) / float(prof.deaths) : float(prof.kills);
            char kdb[16]; std::snprintf(kdb, sizeof kdb, "%.2f", kd);
            S st[6] = {{"Partidas", num(prof.matches)}, {"Abates", num(prof.kills)}, {"Mortes", num(prof.deaths)}, {"Tiros na cabeça", num(prof.headshots)}, {"K/D", kdb}, {"Moedas", num(prof.coins)}};
            float cw = (pr.w - 56 * u_) / 3.0f;
            for (int i = 0; i < 6; ++i) {
                float x = px + 20 * u_ + float(i % 3) * (cw + 8 * u_), y = py + 220 * u_ + float(i / 3) * 120 * u_;
                ui.rrect(x, y, cw - 8 * u_, 104 * u_, 16 * u_, Color{1, 1, 1, 0.07f});
                ui.text(x + (cw - 8 * u_) * 0.5f, y + 16 * u_, 40 * u_, st[i].v, kGold, 1);
                ui.text(x + (cw - 8 * u_) * 0.5f, y + 66 * u_, 22 * u_, st[i].l, Color{1, 1, 1, 0.75f}, 1);
            }
            break;
        }
        case kWeapons: {
            ui.text(pr.x + pr.w - 76 * u_, pr.y + 22 * u_, 22 * u_, "Escolha as armas com que você começa a partida", Color{1, 1, 1, 0.7f}, 2);
            for (int i = 0; i < 4; ++i) {
                R c = weaponCard(i);
                const WeaponDef& wd = kWeaponDefs[i];
                bool eq = prof.loadout[0] == i || prof.loadout[1] == i;
                ui.rrect(c.x, c.y, c.w, c.h, 18 * u_, eq ? Color{0.16f, 0.22f, 0.40f, 1} : Color{1, 1, 1, 0.07f});
                if (eq) ui.rrect(c.x, c.y, c.w, c.h, 18 * u_, kGold, 2.5f * u_);
                ui.icon(kIcPistol, c.x + c.w * 0.5f, c.y + 62 * u_, 96 * u_, i == 3 ? Color{0.75f, 0.55f, 1.0f, 1} : (i == 1 ? Color{1.0f, 0.6f, 0.45f, 1} : kWhite));
                ui.text(c.x + c.w * 0.5f, c.y + 118 * u_, 28 * u_, wd.name, kWhite, 1);
                const char* lbl[4] = {"Dano", "Cadência", "Alcance", "Carregador"};
                float val[4] = {wd.damage / 100.0f, wd.rate / 13.0f, wd.range / 420.0f, float(wd.mag) / 30.0f};
                for (int k = 0; k < 4; ++k) {
                    float y = c.y + 172 * u_ + float(k) * 50 * u_;
                    ui.text(c.x + 14 * u_, y, 19 * u_, lbl[k], Color{1, 1, 1, 0.75f}, 0);
                    ui.rrect(c.x + 14 * u_, y + 24 * u_, c.w - 28 * u_, 9 * u_, 4.5f * u_, Color{1, 1, 1, 0.15f});
                    ui.rrect(c.x + 14 * u_, y + 24 * u_, std::max(9.0f * u_, (c.w - 28 * u_) * clamp01(val[k])), 9 * u_, 4.5f * u_, Color{0.95f, 0.5f, 0.2f, 1});
                }
                if (eq) ui.text(c.x + c.w * 0.5f, c.y + c.h - 40 * u_, 22 * u_, prof.loadout[0] == i ? "ARMA 1" : "ARMA 2", kGold, 1);
            }
            for (int s = 0; s < 2; ++s) {
                R r = slotRect(s);
                ui.rrect(r.x, r.y, r.w, r.h, 16 * u_, Color{1, 1, 1, 0.08f});
                ui.rrect(r.x, r.y, r.w, r.h, 16 * u_, s == selSlot_ ? kGold : Color{1, 1, 1, 0.25f}, (s == selSlot_ ? 3.0f : 1.5f) * u_);
                ui.text(r.x + 18 * u_, r.y + 12 * u_, 20 * u_, s == 0 ? "ARMA 1 (principal)" : "ARMA 2", Color{1, 1, 1, 0.7f}, 0);
                ui.text(r.x + 18 * u_, r.y + 42 * u_, 34 * u_, prof.loadout[s] >= 0 ? kWeaponDefs[prof.loadout[s]].name : "Nenhuma", prof.loadout[s] >= 0 ? kWhite : Color{1, 1, 1, 0.5f}, 0);
            }
            R cr = clearRect();
            ui.rrect(cr.x, cr.y, cr.w, cr.h, 12 * u_, Color{0.55f, 0.18f, 0.2f, 0.95f});
            ui.text(cr.x + cr.w * 0.5f, cr.y + cr.h * 0.5f - 11 * u_, 22 * u_, "Tirar arma 2", kWhite, 1, false);
            ui.text(pr.x + 20 * u_, pr.y + pr.h - 40 * u_, 20 * u_, "Toque no slot e depois na arma. As escolhas valem na próxima partida.", Color{1, 1, 1, 0.6f}, 0);
            break;
        }
        case kVault: {
            const char* names[12] = {"Pistola", "Fuzil", "Submetralhadora", "AWM", "Colete", "Kit médico", "", "", "", "", "", ""};
            float gap = 14 * u_, cw = (pr.w - 5 * gap) / 4.0f, ch = (pr.h - 70 * u_ - 4 * gap - 20 * u_) / 3.0f;
            for (int i = 0; i < 12; ++i) {
                float x = pr.x + gap + float(i % 4) * (cw + gap), y = py + gap + float(i / 4) * (ch + gap);
                bool have = i < 6;
                ui.rrect(x, y, cw, ch, 16 * u_, Color{1, 1, 1, have ? 0.09f : 0.04f});
                if (have) {
                    if (i < 4) ui.icon(kIcPistol, x + cw * 0.5f, y + ch * 0.38f, ch * 0.5f, i == 3 ? Color{0.75f, 0.55f, 1.0f, 1} : kWhite);
                    else ui.icon(i == 4 ? kIcShirt : kIcPlus, x + cw * 0.5f, y + ch * 0.38f, ch * 0.45f, i == 4 ? Color{0.5f, 0.75f, 1.0f, 1} : Color{0.95f, 0.3f, 0.3f, 1});
                    ui.text(x + cw * 0.5f, y + ch * 0.68f, 24 * u_, names[i], kWhite, 1);
                    ui.text(x + cw * 0.5f, y + ch * 0.68f + 30 * u_, 18 * u_, "Desbloqueado", Color{0.5f, 0.9f, 0.55f, 1}, 1);
                } else ui.icon(kIcLock, x + cw * 0.5f, y + ch * 0.5f, ch * 0.4f, Color{1, 1, 1, 0.28f});
            }
            break;
        }
        case kCharacter: {
            ui.text(pr.x + 20 * u_, py + 14 * u_, 30 * u_, prof.name, kWhite, 0);
            ui.text(pr.x + 20 * u_, py + 56 * u_, 22 * u_, "Roupa: B13 padrão", Color{1, 1, 1, 0.7f}, 0);
            static const char* nm[3] = {"Acenar", "Dançar", "Parar"};
            for (int i = 0; i < 3; ++i) {
                R r = emoteRect(i);
                ui.rrect(r.x, r.y, r.w, r.h, 14 * u_, i == emoteSel_ ? Color{0.2f, 0.45f, 0.9f, 0.9f} : Color{1, 1, 1, 0.10f});
                ui.text(r.x + r.w * 0.5f, r.y + r.h * 0.5f - 15 * u_, 30 * u_, nm[i], kWhite, 1, false);
            }
            ui.text(pr.x + 20 * u_, pr.y + pr.h - 70 * u_, 20 * u_, "Arraste na tela para girar o personagem", Color{1, 1, 1, 0.6f}, 0);
            break;
        }
        case kMissions: {
            struct M { const char* t; int cur, goal, reward; };
            M ms[3] = {{"Elimine 10 bots", prof.kills, 10, 50}, {"Acerte 5 tiros na cabeça", prof.headshots, 5, 30}, {"Jogue 3 partidas", prof.matches, 3, 40}};
            for (int i = 0; i < 3; ++i) {
                float y = py + 20 * u_ + float(i) * 132 * u_;
                ui.rrect(pr.x + 20 * u_, y, pr.w - 40 * u_, 116 * u_, 16 * u_, Color{1, 1, 1, 0.07f});
                ui.text(pr.x + 44 * u_, y + 18 * u_, 32 * u_, ms[i].t, kWhite, 0);
                float f = clamp01(float(ms[i].cur) / float(ms[i].goal));
                float bw = pr.w - 340 * u_;
                ui.rrect(pr.x + 44 * u_, y + 70 * u_, bw, 18 * u_, 9 * u_, Color{1, 1, 1, 0.15f});
                if (f > 0.0f) ui.rrect(pr.x + 44 * u_, y + 70 * u_, std::max(18.0f * u_, bw * f), 18 * u_, 9 * u_, Color{0.4f, 0.85f, 0.5f, 1});
                ui.text(pr.x + 60 * u_ + bw, y + 64 * u_, 26 * u_, num(std::min(ms[i].cur, ms[i].goal)) + " / " + num(ms[i].goal), kWhite, 0);
                ui.icon(kIcCoin, pr.x + pr.w - 150 * u_, y + 58 * u_, 44 * u_, kWhite);
                ui.text(pr.x + pr.w - 118 * u_, y + 44 * u_, 30 * u_, "+" + num(ms[i].reward), kGold, 0);
            }
            ui.text(pr.x + 20 * u_, pr.y + pr.h - 40 * u_, 20 * u_, "O progresso conta as partidas contra bots. Resgate de recompensas: em breve.", Color{1, 1, 1, 0.6f}, 0);
            break;
        }
        case kShop: soon(ui, {pr.x, py, pr.w, pr.h - 70 * u_}, "LOJA EM CONSTRUÇÃO", "Skins, armas e diamantes chegam nas próximas versões"); break;
        case kPass: soon(ui, {pr.x, py, pr.w, pr.h - 70 * u_}, "PASSE EM BREVE", "Recompensas por nível e missões da temporada"); break;
        case kEvents: soon(ui, {pr.x, py, pr.w, pr.h - 70 * u_}, "EVENTO DE NATAL", "Participe! Em breve: missões natalinas e prêmios"); break;
        case kLab: soon(ui, {pr.x, py, pr.w, pr.h - 70 * u_}, "LAB EM BREVE", "Aqui você vai testar armas e acessórios"); break;
        case kFriends: soon(ui, {pr.x, py, pr.w, pr.h - 70 * u_}, "AMIGOS (MULTIPLAYER)", "Esquadrão online ainda não existe: por enquanto o jogo é contra bots"); break;
        case kGifts: soon(ui, {pr.x, py, pr.w, pr.h - 70 * u_}, "PRESENTES", "Nenhum presente por enquanto"); break;
        case kCalendar: soon(ui, {pr.x, py, pr.w, pr.h - 70 * u_}, "LOGIN DIÁRIO", "Recompensas diárias em breve"); break;
        default: break;
    }
}

void Lobby::draw(UiRenderer& ui, const Profile& prof, float time) {
    if (hits_.empty()) buildHits();
    // neve caindo por cima do personagem
    for (const Flake& f : snow_) ui.disc(f.x * W_, f.y * H_, f.r * u_ * 1.6f, Color{1, 1, 1, 0.75f});

    auto dark = [&](const R& r, float rad = 14.0f) { ui.rrect(r.x, r.y, r.w, r.h, rad * u_, kDark); ui.rrect(r.x, r.y, r.w, r.h, rad * u_, Color{1, 1, 1, 0.10f}, 1.5f * u_); };
    auto ctext = [&](const R& r, float px, const std::string& s, const Color& c) { ui.text(r.x + r.w * 0.5f, r.y + r.h * 0.5f - px * 0.5f, px, s, c, 1); };

    // ---- perfil
    {
        R r = rectL(0, 10, 390, 80);
        ui.rrect(r.x - 30 * u_, r.y, r.w + 30 * u_, r.h, 10 * u_, kDark);
        ui.rrect(r.x - 30 * u_, r.y + r.h - 6 * u_, r.w + 30 * u_, 6 * u_, 3 * u_, Color{0.85f, 0.1f, 0.12f, 0.95f});
        ui.disc(59 * u_, 52 * u_, 42 * u_, Color{0.9f, 0.6f, 0.65f, 1}, 0.06f);
        ui.disc(59 * u_, 52 * u_, 39 * u_, Color{0.12f, 0.14f, 0.24f, 1});
        ui.icon(kIcUser, 59 * u_, 52 * u_, 52 * u_, kWhite);
        ui.text(118 * u_, 22 * u_, 28 * u_, prof.name, kWhite, 0);
        ui.text(118 * u_, 54 * u_, 22 * u_, "Nv. " + num(prof.level()), Color{1, 1, 1, 0.75f}, 0);
    }
    // ---- moedas e diamantes
    {
        R r = rectL(400, 14, 440, 62);
        dark(r, 16);
        ui.icon(kIcCoin, 445 * u_, 45 * u_, 42 * u_, kWhite);
        ui.text(480 * u_, 29 * u_, 30 * u_, num(prof.coins), kWhite, 0);
        ui.rrect(580 * u_, 28 * u_, 2 * u_, 34 * u_, 1 * u_, Color{1, 1, 1, 0.25f});
        ui.icon(kIcDiamond, 625 * u_, 45 * u_, 42 * u_, kWhite);
        ui.text(660 * u_, 29 * u_, 30 * u_, num(prof.diamonds), kWhite, 0);
        R pl = rectL(780, 20, 48, 50);
        ui.rrect(pl.x, pl.y, pl.w, pl.h, 10 * u_, Color{0.08f, 0.1f, 0.2f, 1});
        ui.rrect(pl.x, pl.y, pl.w, pl.h, 10 * u_, Color{1, 1, 1, 0.8f}, 2 * u_);
        ui.icon(kIcPlus, pl.x + pl.w * 0.5f, pl.y + pl.h * 0.5f, 28 * u_, kWhite);
    }
    // ---- icones do topo direito
    {
        static const float tx[5] = {1320, 1398, 1477, 1554, 1628};
        static const int ic[5] = {kIcCalendar, kIcGift, kIcPeople, kIcGear, kIcChart};
        for (int i = 0; i < 5; ++i) {
            R r = rectR(tx[i] - 31, 14, 62, 62);
            dark(r, 12);
            ui.icon(ic[i], r.x + r.w * 0.5f, r.y + r.h * 0.5f, 40 * u_, kWhite);
            if (i == 1) { ui.disc(r.x + r.w - 6 * u_, r.y + 8 * u_, 11 * u_, Color{0.95f, 0.15f, 0.18f, 1}); ui.text(r.x + r.w - 6 * u_, r.y - 1 * u_, 16 * u_, "!", kWhite, 1, false); }
        }
    }
    // ---- banner do evento
    {
        R r = rectL(14, 115, 371, 147);
        ui.rrect(r.x, r.y, r.w, r.h, 14 * u_, Color{0.50f, 0.04f, 0.07f, 0.96f});
        ui.rrect(r.x, r.y, r.w, r.h * 0.5f, 14 * u_, Color{0.9f, 0.12f, 0.14f, 0.35f});
        ui.rrect(r.x, r.y, r.w, r.h, 14 * u_, Color{1, 0.5f, 0.5f, 0.55f}, 2 * u_);
        ui.icon(kIcGiftGold, r.x + 85 * u_, r.y + 82 * u_, 118 * u_, kWhite);
        ui.text(r.x + 292 * u_, r.y + 20 * u_, 44 * u_, "EVENTO", kWhite, 1);
        ui.text(r.x + 292 * u_, r.y + 62 * u_, 44 * u_, "DE NATAL", kWhite, 1);
        ui.text(r.x + 292 * u_, r.y + 112 * u_, 26 * u_, "PARTICIPE!", kGold, 1);
    }
    // ---- menu lateral
    {
        const char* nm[4] = {"LOJA", "PASSE", "MISSÕES", "EVENTOS"};
        int ic[4] = {kIcCart, kIcStar, kIcClipboard, kIcTrophy};
        float w[4] = {170, 185, 205, 205};
        for (int i = 0; i < 4; ++i) {
            R r = rectL(14, 288.0f + 85.0f * float(i), w[i], 70);
            dark(r, 14);
            ui.icon(ic[i], r.x + 40 * u_, r.y + 35 * u_, 46 * u_, ic[i] == kIcStar || ic[i] == kIcTrophy ? kWhite : kGold);
            ui.text(r.x + 78 * u_, r.y + 35 * u_ - 15 * u_, 31 * u_, nm[i], kWhite, 0);
        }
    }
    // ---- aviso (ex.: falha ao conectar no servidor)
    if (noticeT_ > 0.0f) {
        float a = std::min(1.0f, noticeT_ * 2.0f), tw = ui.textWidth(notice_, 26 * u_) + 60 * u_;
        R r{W_ * 0.5f - tw * 0.5f, H_ * 0.12f, tw, 56 * u_};
        ui.rrect(r.x, r.y, r.w, r.h, 14 * u_, Color{0.45f, 0.06f, 0.08f, 0.94f * a});
        ui.rrect(r.x, r.y, r.w, r.h, 14 * u_, Color{1, 0.6f, 0.55f, 0.8f * a}, 2 * u_);
        ui.text(W_ * 0.5f, r.y + 14 * u_, 26 * u_, notice_, Color{1, 1, 1, a}, 1);
    }
    // ---- chat
    {
        R r = rectL(14, 760, 404, 60);
        ui.rrect(r.x, r.y, r.w, r.h, 12 * u_, Color{0.04f, 0.05f, 0.1f, 0.65f});
        ui.rrect(r.x, r.y, 80 * u_, r.h, 12 * u_, Color{0.04f, 0.05f, 0.1f, 0.9f});
        ui.icon(kIcChat, r.x + 40 * u_, r.y + 30 * u_, 46 * u_, kWhite);
        ui.text(r.x + 98 * u_, r.y + 30 * u_ - 11 * u_, 22 * u_, "Bem-vindo ao jogo!", Color{1, 1, 1, 0.9f}, 0);
    }
    // ---- barra de baixo
    {
        R r = rectL(125, 848, 990, 64);
        dark(r, 14);
        const char* nm[4] = {"COFRE", "ARMAS", "PERSONAGEM", "LAB"};
        int ic[4] = {kIcBackpack, kIcPistol, kIcShirt, kIcFlask};
        float bx[5] = {125, 350, 582, 870, 1115};
        Panel pn[4] = {kVault, kWeapons, kCharacter, kLab};
        for (int i = 0; i < 4; ++i) {
            R s = rectL(bx[i], 848, bx[i + 1] - bx[i], 64);
            if (panel_ == pn[i]) ui.rrect(s.x + 3 * u_, s.y + 3 * u_, s.w - 6 * u_, s.h - 6 * u_, 12 * u_, Color{1, 1, 1, 0.14f});
            float cxs = s.x + s.w * 0.5f, tw = ui.textWidth(nm[i], 28 * u_);
            ui.icon(ic[i], cxs - tw * 0.5f - 26 * u_, s.y + s.h * 0.5f, 40 * u_, kWhite);
            ui.text(cxs + 18 * u_, s.y + s.h * 0.5f - 14 * u_, 28 * u_, nm[i], kWhite, 1);
            if (i > 0) ui.rrect(s.x - 1 * u_, s.y + 16 * u_, 2 * u_, 32 * u_, 1 * u_, Color{1, 1, 1, 0.2f});
        }
    }
    // ---- modo de jogo
    {
        R r = rectR(1258, 665, 400, 90);
        dark(r, 14);
        if (!Profile::isRanked(prof.mode) ||
            !ui.rankIcon(rankTier(Profile::isCs(prof.mode) ? prof.csPoints : prof.brPoints), r.x + 45 * u_, r.y + 45 * u_, 76 * u_))
            ui.icon(kIcCrown, r.x + 45 * u_, r.y + 45 * u_, 56 * u_, Color{1.0f, 0.80f, 0.25f, 1});
        ui.text(r.x + 94 * u_, r.y + 14 * u_, 26 * u_, Profile::modeName(prof.mode), kWhite, 0);
        ui.text(r.x + 94 * u_, r.y + 50 * u_, 22 * u_, Profile::isRanked(prof.mode)
            ? rankLabel(Profile::isCs(prof.mode) ? prof.csPoints : prof.brPoints) + " · " + num(Profile::isCs(prof.mode) ? prof.csPoints : prof.brPoints) + " pts"
            : Profile::modeSub(prof.mode), Color{1, 0.88f, 0.45f, 0.95f}, 0);
        ui.rrect(r.x + 310 * u_, r.y + 14 * u_, 2 * u_, 62 * u_, 1 * u_, Color{1, 1, 1, 0.25f});
        ui.icon(kIcPeople, r.x + 355 * u_, r.y + 47 * u_, 46 * u_, kWhite);
    }
    // ---- presente pequeno
    {
        R r = rectR(1218, 790, 116, 105);
        dark(r, 14);
        ui.icon(kIcGiftGold, r.x + r.w * 0.5f, r.y + r.h * 0.5f, 74 * u_, kWhite);
    }
    // ---- JOGAR
    {
        R r = rectR(1345, 772, 313, 128);
        float pulse = 0.5f + 0.5f * std::sin(time * 3.0f);
        ui.rrect(r.x - 6 * u_, r.y - 6 * u_, r.w + 12 * u_, r.h + 12 * u_, 24 * u_, Color{1, 0.8f, 0.2f, 0.10f + 0.18f * pulse});
        ui.rrect(r.x, r.y + 8 * u_, r.w, r.h, 20 * u_, Color{0.62f, 0.38f, 0.02f, 1});
        ui.rrect(r.x, r.y, r.w, r.h, 20 * u_, Color{1.0f, 0.78f, 0.08f, 1});
        ui.rrect(r.x + 8 * u_, r.y + 6 * u_, r.w - 16 * u_, r.h * 0.42f, 14 * u_, Color{1, 0.95f, 0.55f, 0.55f});
        ui.rrect(r.x, r.y, r.w, r.h, 20 * u_, Color{1, 1, 1, 0.9f}, 2.5f * u_);
        ctext(r, 78 * u_, "JOGAR", Color{0.10f, 0.07f, 0.04f, 1});
    }
    if (panel_ != kPanelNone) {
        ui.rrect(0, 0, W_, H_, 0, Color{0, 0, 0, panel_ == kProfile ? 0.25f : 0.45f});
        drawPanel(ui, prof);
    }
}


// ============================================================ pagina de perfil
// Organizacao pedida pelo Joao: menu lateral, personagem 3D do jogo no centro (desenhado atras),
// cartao do jogador a direita. Sem aba de armas, sem pet/mascote/insignias por enquanto.
void Lobby::drawProfilePage(UiRenderer& ui, const Profile& prof) {
    R pr = panelRect();
    ui.rrect(pr.x, pr.y, pr.w, 76 * u_, 18 * u_, Color{0.05f, 0.06f, 0.13f, 0.92f});
    ui.text(pr.x + 26 * u_, pr.y + 16 * u_, 40 * u_, "PERFIL", kWhite, 0);
    ui.text(pr.x + pr.w - 90 * u_, pr.y + 24 * u_, 24 * u_, "RUFIRE", kGold, 2);
    R c = closeRect();
    ui.rrect(c.x, c.y, c.w, c.h, 12 * u_, Color{0.85f, 0.2f, 0.22f, 1});
    ui.text(c.x + c.w * 0.5f, c.y + c.h * 0.5f - 15 * u_, 30 * u_, "X", kWhite, 1, false);

    static const char* menu[7] = {"GALERIA", "VISÃO GERAL", "FUNÇÃO", "HISTÓRICO", "ÁLBUM", "CREDIBILIDADE", "LISTA DE DESEJOS"};
    for (int i = 0; i < 7; ++i) {
        R r = profMenuRect(i);
        bool sel = i == profTab_;
        ui.rrect(r.x, r.y, r.w, r.h, 10 * u_, sel ? Color{1.0f, 0.78f, 0.08f, 1} : Color{0.05f, 0.06f, 0.13f, 0.88f});
        ui.text(r.x + 20 * u_, r.y + r.h * 0.5f - 14 * u_, 27 * u_, menu[i], sel ? Color{0.1f, 0.08f, 0.04f, 1} : kWhite, 0, false);
    }
    ui.text(pr.x + 20 * u_, pr.y + pr.h - 44 * u_, 20 * u_, "Arraste para girar o personagem", Color{1, 1, 1, 0.75f}, 0);

    // cartao do jogador (direita)
    R card{pr.x + pr.w - 560 * u_, pr.y + 96 * u_, 540 * u_, pr.h - 130 * u_};
    ui.rrect(card.x, card.y, card.w, card.h, 18 * u_, Color{0.05f, 0.06f, 0.13f, 0.94f});
    ui.rrect(card.x, card.y, card.w, card.h, 18 * u_, Color{0.45f, 0.55f, 1.0f, 0.5f}, 2.0f * u_);
    ui.disc(card.x + 74 * u_, card.y + 74 * u_, 52 * u_, Color{0.9f, 0.6f, 0.65f, 1}, 0.06f);
    ui.disc(card.x + 74 * u_, card.y + 74 * u_, 48 * u_, Color{0.12f, 0.14f, 0.24f, 1});
    ui.icon(kIcUser, card.x + 74 * u_, card.y + 74 * u_, 64 * u_, kWhite);
    ui.text(card.x + 144 * u_, card.y + 30 * u_, 36 * u_, prof.name, kWhite, 0);
    ui.text(card.x + 144 * u_, card.y + 76 * u_, 24 * u_, "Nível " + num(prof.level()) + "  ·  " + num(prof.xp % 100) + "/100 XP", Color{1, 1, 1, 0.8f}, 0);
    std::string uid = prof.guestId.empty() ? "(gerando...)" : prof.guestId;
    if (uid.size() > 26) uid = uid.substr(0, 26) + "...";
    ui.text(card.x + 28 * u_, card.y + 146 * u_, 21 * u_, "UID: " + uid, Color{1, 1, 1, 0.75f}, 0);
    ui.text(card.x + 28 * u_, card.y + 178 * u_, 21 * u_, account_.statusText(prof), Color{0.6f, 0.9f, 0.65f, 1}, 0);
    // patentes BR / CS
    auto rankBox = [&](float y, const char* title, int pts) {
        int t = rankTier(pts);
        Color tc{kRankTiers[t].r, kRankTiers[t].g, kRankTiers[t].b, 1};
        ui.rrect(card.x + 24 * u_, y, card.w - 48 * u_, 96 * u_, 14 * u_, Color{1, 1, 1, 0.07f});
        if (!ui.rankIcon(t, card.x + 66 * u_, y + 48 * u_, 84 * u_, 1.0f))
            ui.icon(kIcTrophy, card.x + 66 * u_, y + 48 * u_, 56 * u_, tc);
        ui.text(card.x + 108 * u_, y + 14 * u_, 22 * u_, title, Color{1, 1, 1, 0.8f}, 0);
        ui.text(card.x + 108 * u_, y + 42 * u_, 32 * u_, rankLabel(pts), tc, 0);
        ui.text(card.x + card.w - 28 * u_, y + 46 * u_, 24 * u_, num(pts) + " pts", kWhite, 2);
    };
    rankBox(card.y + 222 * u_, "BR RANQUEADO", prof.brPoints);
    rankBox(card.y + 332 * u_, "CS RANQUEADO", prof.csPoints);
    ui.text(card.x + 28 * u_, card.y + 452 * u_, 25 * u_, "\"" + prof.phrase + "\"", Color{1, 0.88f, 0.45f, 1}, 0);
    ui.text(card.x + 28 * u_, card.y + card.h - 46 * u_, 21 * u_,
            "Moedas " + num(prof.coins) + "  ·  Diamantes " + num(prof.diamonds) + "  ·  Credibilidade " + num(prof.credibility),
            Color{1, 1, 1, 0.8f}, 0);

    // conteudo da aba (centro-esquerda, sem cobrir o personagem todo)
    float cx = pr.x + 340 * u_, cy = pr.y + 110 * u_;
    auto line = [&](float y, const std::string& s, float px = 26.0f, Color col = kWhite) { ui.text(cx, y, px * u_, s, col, 0); };
    switch (profTab_) {
        case 0: {   // Galeria
            line(cy, "Galeria do jogador", 34);
            line(cy + 64 * u_, "Partidas: " + num(prof.matches) + "   Vitórias: " + num(prof.wins));
            line(cy + 110 * u_, "Top 10: " + num(prof.top10) + "   Abates: " + num(prof.kills));
            line(cy + 156 * u_, "Patente BR: " + rankLabel(prof.brPoints));
            line(cy + 202 * u_, "Patente CS: " + rankLabel(prof.csPoints));
            line(cy + 262 * u_, "Temporada " + num(prof.season), 24, Color{1, 1, 1, 0.75f});
            break;
        }
        case 1: {   // Visao Geral
            float kd = prof.deaths > 0 ? float(prof.kills) / float(prof.deaths) : float(prof.kills);
            char kdb[32]; std::snprintf(kdb, sizeof kdb, "K/D: %.2f", kd);
            line(cy, "Visão geral", 34);
            line(cy + 64 * u_, "Nível " + num(prof.level()) + " (" + num(prof.xp) + " XP)");
            line(cy + 110 * u_, kdb);
            line(cy + 156 * u_, "Mortes: " + num(prof.deaths) + "   Cabeças: " + num(prof.headshots));
            line(cy + 202 * u_, "Moedas: " + num(prof.coins) + "   Diamantes: " + num(prof.diamonds));
            break;
        }
        case 2: {   // Funcao: conta
            line(cy, "Conta", 34);
            line(cy + 56 * u_, account_.statusText(prof), 24, Color{0.6f, 0.9f, 0.65f, 1});
            line(cy + 96 * u_, "UID: " + uid, 22, Color{1, 1, 1, 0.8f});
            auto btn = [&](float y, const std::string& s, Color bg) {
                ui.rrect(cx, y, 420 * u_, 58 * u_, 12 * u_, bg);
                ui.text(cx + 210 * u_, y + 15 * u_, 25 * u_, s, kWhite, 1, false);
            };
            // posicoes casam com os toques em tap()
            btn(pr.y + 300 * u_, "Trocar nome: " + prof.name, Color{0.16f, 0.22f, 0.40f, 1});
            btn(pr.y + 378 * u_, "Trocar frase do perfil", Color{0.16f, 0.22f, 0.40f, 1});
            btn(pr.y + 456 * u_, prof.accountKind == 2 ? "Google vinculado" : "Vincular conta Google", Color{0.75f, 0.25f, 0.20f, 1});
            line(pr.y + 532 * u_, "Vincular o Google mantém ID,", 21, Color{1, 1, 1, 0.7f});
            line(pr.y + 562 * u_, "patente e progresso.", 21, Color{1, 1, 1, 0.7f});
            break;
        }
        case 3: {   // Historico
            line(cy, "Histórico de partidas", 34);
            if (prof.history.empty()) line(cy + 70 * u_, "Nenhuma partida ainda. Bora jogar!", 25, Color{1, 1, 1, 0.8f});
            for (size_t i = 0; i < prof.history.size() && i < 8; ++i)
                line(cy + 66 * u_ + float(i) * 48 * u_, prof.history[i], 24);
            break;
        }
        case 4: {   // Album: conquistas reais pelas estatisticas
            line(cy, "Álbum de conquistas", 34);
            struct A { const char* t; bool ok; };
            A as[6] = {{"Primeiro abate", prof.kills >= 1}, {"10 abates", prof.kills >= 10},
                       {"Primeira vitória", prof.wins >= 1}, {"Top 10", prof.top10 >= 1},
                       {"5 tiros na cabeça", prof.headshots >= 5}, {"Patente Veterano (BR)", prof.brPoints >= 320}};
            for (int i = 0; i < 6; ++i) {
                float y = cy + 64 * u_ + float(i) * 62 * u_;
                ui.icon(as[i].ok ? kIcCheck : kIcLock, cx + 24 * u_, y + 16 * u_, 36 * u_,
                        as[i].ok ? Color{0.45f, 0.9f, 0.5f, 1} : Color{1, 1, 1, 0.4f});
                line(y, std::string("     ") + as[i].t, 26, as[i].ok ? kWhite : Color{1, 1, 1, 0.55f});
            }
            break;
        }
        case 5: {   // Credibilidade
            line(cy, "Credibilidade da conta", 34);
            ui.rrect(cx, cy + 70 * u_, 460 * u_, 26 * u_, 13 * u_, Color{1, 1, 1, 0.15f});
            ui.rrect(cx, cy + 70 * u_, std::max(26.0f * u_, 460 * u_ * prof.credibility / 100.0f), 26 * u_, 13 * u_,
                     prof.credibility >= 80 ? Color{0.4f, 0.85f, 0.5f, 1} : Color{0.95f, 0.5f, 0.2f, 1});
            line(cy + 112 * u_, num(prof.credibility) + " / 100");
            line(cy + 170 * u_, "Jogue limpo: o anti-cheat do", 23, Color{1, 1, 1, 0.8f});
            line(cy + 202 * u_, "servidor pune trapaça e derruba", 23, Color{1, 1, 1, 0.8f});
            line(cy + 234 * u_, "a credibilidade (e pode banir).", 23, Color{1, 1, 1, 0.8f});
            break;
        }
        default: {   // Lista de desejos
            line(cy, "Lista de desejos", 34);
            static const char* items[6] = {"Skin dourada do fuzil", "Roupa ninja", "Paraquedas neon",
                                           "Emote de dança 2", "Mochila dragão", "Efeito de abate raio"};
            for (int i = 0; i < 6; ++i) {
                R r{pr.x + 360 * u_, pr.y + 150 * u_ + float(i) * 72 * u_, 560 * u_, 60 * u_};
                bool want = (prof.wishlist & (1 << i)) != 0;
                ui.rrect(r.x, r.y, r.w, r.h, 12 * u_, want ? Color{0.35f, 0.28f, 0.05f, 0.95f} : Color{0.05f, 0.06f, 0.13f, 0.88f});
                ui.icon(want ? kIcCheck : kIcStar, r.x + 34 * u_, r.y + r.h * 0.5f, 38 * u_, want ? kGold : Color{1, 1, 1, 0.6f});
                ui.text(r.x + 68 * u_, r.y + r.h * 0.5f - 14 * u_, 26 * u_, items[i], kWhite, 0, false);
            }
            break;
        }
    }
}

// ============================================================ pagina de patente (BR / CS)
void Lobby::drawRankPage(UiRenderer& ui, const Profile& prof) {
    R pr = panelRect();
    ui.rrect(pr.x, pr.y, pr.w, pr.h, 22 * u_, kDarkSolid);
    ui.rrect(pr.x, pr.y, pr.w, pr.h, 22 * u_, Color{0.45f, 0.55f, 1.0f, 0.45f}, 2.0f * u_);
    static const char* tabs[2] = {"BR RANQUEADO", "CS RANQUEADO"};
    for (int i = 0; i < 2; ++i) {
        R r = rankTabRect(i);
        bool sel = i == rankTab_;
        ui.rrect(r.x, r.y, r.w, r.h, 12 * u_, sel ? Color{1.0f, 0.78f, 0.08f, 1} : Color{1, 1, 1, 0.10f});
        ui.text(r.x + r.w * 0.5f, r.y + r.h * 0.5f - 15 * u_, 29 * u_, tabs[i], sel ? Color{0.1f, 0.08f, 0.04f, 1} : kWhite, 1, false);
    }
    ui.text(pr.x + pr.w - 110 * u_, pr.y + 30 * u_, 26 * u_, "Temporada " + num(prof.season), Color{1, 1, 1, 0.85f}, 2);
    R c = closeRect();
    ui.rrect(c.x, c.y, c.w, c.h, 12 * u_, Color{0.85f, 0.2f, 0.22f, 1});
    ui.text(c.x + c.w * 0.5f, c.y + c.h * 0.5f - 15 * u_, 30 * u_, "X", kWhite, 1, false);

    int pts = rankTab_ == 0 ? prof.brPoints : prof.csPoints;
    int claimed = rankTab_ == 0 ? prof.claimedBr : prof.claimedCs;
    int t = rankTier(pts);
    Color tc{kRankTiers[t].r, kRankTiers[t].g, kRankTiers[t].b, 1};

    // trilha de patentes (esquerda)
    for (int i = kRankTierCount - 1; i >= 0; --i) {
        float y = pr.y + 104 * u_ + float(kRankTierCount - 1 - i) * 62 * u_;
        bool cur = i == t, reached = pts >= kRankTiers[i].points;
        Color col{kRankTiers[i].r, kRankTiers[i].g, kRankTiers[i].b, reached ? 1.0f : 0.35f};
        ui.rrect(pr.x + 26 * u_, y, 360 * u_, 54 * u_, 14 * u_, cur ? Color{1, 1, 1, 0.16f} : Color{1, 1, 1, 0.05f});
        if (cur) ui.rrect(pr.x + 26 * u_, y, 360 * u_, 54 * u_, 14 * u_, col, 2.5f * u_);
        if (!ui.rankIcon(i, pr.x + 62 * u_, y + 27 * u_, 52 * u_, reached ? 1.0f : 0.35f))
            ui.icon(kIcTrophy, pr.x + 62 * u_, y + 27 * u_, 40 * u_, col);
        ui.text(pr.x + 98 * u_, y + 13 * u_, 28 * u_, kRankTiers[i].name, reached ? kWhite : Color{1, 1, 1, 0.5f}, 0);
        ui.text(pr.x + 366 * u_, y + 16 * u_, 22 * u_, num(kRankTiers[i].points), Color{1, 1, 1, 0.7f}, 2);
    }

    // patente atual (direita)
    float rx = pr.x + 450 * u_, rw = pr.w - 500 * u_;
    ui.text(rx + rw * 0.5f, pr.y + 104 * u_, 30 * u_, rankTab_ == 0 ? "Sua patente no BR" : "Sua patente no CS", Color{1, 1, 1, 0.85f}, 1);
    if (!ui.rankIcon(t, rx + rw * 0.5f, pr.y + 242 * u_, 240 * u_, 1.0f))
        ui.icon(kIcTrophy, rx + rw * 0.5f, pr.y + 250 * u_, 190 * u_, tc);
    ui.text(rx + rw * 0.5f, pr.y + 366 * u_, 52 * u_, rankLabel(pts), tc, 1);
    std::string div = rankIsMax(pts) ? "Patente máxima · só acumula pontos"
                                     : "Divisão " + std::string(rankDivisionRoman(rankDivision(pts))) + " de V";
    ui.text(rx + rw * 0.5f, pr.y + 430 * u_, 30 * u_, div, kGold, 1);
    ui.rrect(rx + 30 * u_, pr.y + 486 * u_, rw - 60 * u_, 24 * u_, 12 * u_, Color{1, 1, 1, 0.15f});
    ui.rrect(rx + 30 * u_, pr.y + 486 * u_, std::max(24.0f * u_, (rw - 60 * u_) * rankProgress(pts)), 24 * u_, 12 * u_, tc);
    std::string prog = rankIsMax(pts)
        ? num(pts) + " pts - patente máxima!"
        : num(pts) + " / " + num(rankNextPoints(pts)) + " pts para " + rankNextLabel(pts);
    ui.text(rx + rw * 0.5f, pr.y + 522 * u_, 25 * u_, prog, kWhite, 1);
    ui.text(rx + rw * 0.5f, pr.y + 562 * u_, 22 * u_,
            rankTab_ == 0 ? "Pontos: colocação + abates na partida" : "Pontos: abates + vitória da sala",
            Color{1, 1, 1, 0.75f}, 1);

    // recompensas da trilha
    float ry = pr.y + pr.h - 210 * u_;
    ui.text(pr.x + 26 * u_, ry - 44 * u_, 26 * u_, "Recompensas da temporada", kWhite, 0);
    for (int i = 0; i < kRankRewardCount; ++i) {
        float x = pr.x + 26 * u_ + float(i) * 178 * u_;
        bool ok = pts >= kRankRewardPoints[i], done = (claimed & (1 << i)) != 0;
        ui.rrect(x, ry, 164 * u_, 104 * u_, 14 * u_, done ? Color{0.15f, 0.35f, 0.18f, 1} : (ok ? Color{0.40f, 0.30f, 0.05f, 1} : Color{1, 1, 1, 0.06f}));
        ui.icon(done ? kIcCheck : kIcCoin, x + 82 * u_, ry + 36 * u_, 44 * u_, kWhite);
        ui.text(x + 82 * u_, ry + 62 * u_, 23 * u_, "+" + num(kRankRewardCoins[i]), kGold, 1);
        ui.text(x + 82 * u_, ry + 88 * u_, 18 * u_, num(kRankRewardPoints[i]) + " pts", Color{1, 1, 1, 0.75f}, 1);
    }
    R claim = rankClaimRect();
    ui.rrect(claim.x, claim.y, claim.w, claim.h, 14 * u_, Color{0.2f, 0.7f, 0.3f, 1});
    ui.text(claim.x + claim.w * 0.5f, claim.y + claim.h * 0.5f - 15 * u_, 29 * u_, "RESGATAR", kWhite, 1, false);
}

}  // namespace br
