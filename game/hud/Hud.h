#pragma once
#include <vector>
#include "gameplay/Match.h"
#include "input/TouchControls.h"
#include "player/Player.h"
#include "renderer/UiRenderer.h"

namespace br {

// HUD de batalha estilo Free Fire (celular deitado): analogico, botao de tiro grande (e um segundo a esquerda), pulo, agachar,
// recarregar, mira, pegar item, curar, 2 slots de arma, vida/colete, municao, minimapa, bussola, avisos e modo de edicao
// (botoes moveis). Apenas desenha; a logica fica em Match e TouchControls.
struct HudBotLabel { float x, y, health01; int id; float scale; std::string name; };          // nome + vida do bot (posicao na tela)
struct HudPop { float x, y; int dmg; bool head; float alpha, scale; };      // numero de dano (cabeca vermelho, corpo amarelo)
struct HudExtras {
    int scope = 0;           // ScopeType ativo
    float scopeBlend = 0.0f; // 0..1: quanto da visao pela luneta ja esta valendo
    std::vector<HudBotLabel> labels;
    std::vector<HudPop> pops;
    // marcacao do mapa: direcao (rad, 0 = norte) e distancia (m); se aparece na tela, posicao em pixels
    bool hasMarker = false; float markerBearing = 0.0f, markerDist = 0.0f;
    int pingMs = -1;         // online: latencia (ms); -1 = nao mostra
    bool markerOnScreen = false; float markerSX = 0.0f, markerSY = 0.0f;
};

// mapa grande (aberto ao tocar no minimapa)
struct MapLayout { float x, y, s; float closeX, closeY, closeR; float remX, remY, remW, remH; };

class Hud {
public:
    static MapLayout mapLayout(float W, float H, float dp);
    static void drawMap(UiRenderer& ui, float W, float H, float dp, const Match& m, const Vec3& playerPos, float playerYaw, float time);
    static void drawPin(UiRenderer& ui, float x, float y, float size, float alpha = 1.0f);   // alfinete vermelho; a ponta fica em (x, y)
    static void drawSettingsPanel(UiRenderer& ui, const TouchControls& tc);   // tela de ajustes (usada no jogo e no lobby)
    static void updateVisibility(TouchControls& tc, const Match& m);
    // minimapa: ui.setMinimap ja foi chamado; camHeading = angulo (rad) da camera, 0 = norte (-z), positivo para leste (+x)
    static void draw(UiRenderer& ui, const TouchControls& tc, const Match& m, const Player& p, const Vec3& playerPos, float camHeading, float fps, float altitude, const HudExtras* ex = nullptr);
};

}  // namespace br
