#pragma once
#include <vector>
#include "lobby/Account.h"
#include "lobby/Profile.h"
#include "renderer/UiRenderer.h"

namespace br {

// indices do atlas ui_icons.png (tools/asset_pipeline/make_ui_icons.py)
enum Icon { kIcUser = 0, kIcCart, kIcStar, kIcClipboard, kIcTrophy, kIcCalendar, kIcGift, kIcPeople, kIcGear, kIcChart, kIcBackpack, kIcPistol,
            kIcShirt, kIcFlask, kIcCrown, kIcCoin, kIcDiamond, kIcChat, kIcPlus, kIcGiftGold, kIcLock, kIcCheck };

enum LobbyAction { kLobbyNone = 0, kLobbyPlay, kLobbySettings };

// Lobby do jogo (layout da imagem de referencia: perfil e moedas no topo, menu LOJA/PASSE/MISSOES/EVENTOS a esquerda, abas
// COFRE/ARMAS/PERSONAGEM/LAB embaixo, modo de jogo e JOGAR a direita, personagem no centro). Sem GL: so desenha pelo UiRenderer.
// As coordenadas de referencia sao da imagem 1672 x 941; tudo escala pela altura da tela e gruda nas bordas esquerda/direita.
class Lobby {
public:
    enum Panel { kPanelNone = 0, kShop, kPass, kMissions, kEvents, kVault, kWeapons, kCharacter, kLab, kProfile, kFriends, kGifts, kCalendar, kRank, kPanelCount };

    void resize(int w, int h) { W_ = float(w); H_ = float(h); u_ = H_ / 941.0f; }
    // toque simples; devolve a acao pedida (jogar, abrir ajustes). Mexe no perfil (arma, modo) quando preciso.
    int tap(float x, float y, Profile& prof);
    void update(float dt);
    void showNotice(const std::string& s) { notice_ = s; noticeT_ = 4.5f; }
    void drawBackground(UiRenderer& ui);                                   // fundo (modo "cover") + sombra do personagem
    void draw(UiRenderer& ui, const Profile& prof, float time);            // neve + interface
    // onde o personagem 3D fica na tela: pes (px) e pixels por metro (altura de 1,8 m)
    void anchor(float& feetX, float& feetY, float& pxPerMeter) const;
    Panel panel() const { return panel_; }
    Account& account() { return account_; }
    void openPanel(Panel p) { panel_ = p; }
    int takeEmote() { int e = emote_; emote_ = -1; return e; }   // 0 parar, 1 acenar, 2 dancar; -1 nada

private:
    struct R { float x, y, w, h; bool in(float px, float py) const { return px >= x && px <= x + w && py >= y && py <= y + h; } };
    enum Btn { bNone = 0, bProfile, bCurrency, bPlus, bCalendar, bGift, bFriends, bGear, bStats, bBanner, bShop, bPass, bMissions, bEvents, bChat, bVault, bWeapons,
               bCharacter, bLab, bMode, bModeFriends, bGiftSmall, bPlay };
    struct Hit { R r; int id; };
    R rectL(float x, float y, float w, float h) const { return {x * u_, y * u_, w * u_, h * u_}; }                       // ancorado a esquerda
    R rectR(float x, float y, float w, float h) const { return {W_ - (1672.0f - x) * u_, y * u_, w * u_, h * u_}; }     // ancorado a direita
    void buildHits();
    R panelRect() const;
    R closeRect() const;
    R weaponCard(int i) const;
    R slotRect(int s) const;
    R clearRect() const;
    R emoteRect(int i) const;
    void drawPanel(UiRenderer& ui, const Profile& prof);
    void drawProfilePage(UiRenderer& ui, const Profile& prof);
    void drawRankPage(UiRenderer& ui, const Profile& prof);
    R profMenuRect(int i) const;
    R rankTabRect(int i) const;
    R rankClaimRect() const;
    void panelBox(UiRenderer& ui, const R& r, const char* title);
    void soon(UiRenderer& ui, const R& pr, const char* l1, const char* l2);

    float W_ = 1280, H_ = 720, u_ = 720.0f / 941.0f, time_ = 0.0f;
    std::vector<Hit> hits_;
    Panel panel_ = kPanelNone;
    int selSlot_ = 0, emote_ = -1, emoteSel_ = 0;
    int profTab_ = 0;   // aba do perfil: 0 Galeria, 1 Visao Geral, 2 Funcao, 3 Historico, 4 Album, 5 Credibilidade, 6 Desejos
    int rankTab_ = 0;   // 0 BR, 1 CS
    Account account_;
    struct Flake { float x, y, v, r, ph; };
    std::vector<Flake> snow_;
    std::string notice_; float noticeT_ = 0.0f;
};

}  // namespace br
