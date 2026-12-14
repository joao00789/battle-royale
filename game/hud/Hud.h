#pragma once
#include "gameplay/Match.h"
#include "input/TouchControls.h"
#include "player/Player.h"
#include "renderer/UiRenderer.h"

namespace br {

// HUD de batalha estilo Free Fire (celular deitado): analogico, botao de tiro grande (e um segundo a esquerda), pulo, agachar,
// recarregar, mira, pegar item, curar, 2 slots de arma, vida/colete, municao, minimapa, bussola, avisos e modo de edicao
// (botoes moveis). Apenas desenha; a logica fica em Match e TouchControls.
class Hud {
public:
    static void updateVisibility(TouchControls& tc, const Match& m);
    // minimapa: ui.setMinimap ja foi chamado; camHeading = angulo (rad) da camera, 0 = norte (-z), positivo para leste (+x)
    static void draw(UiRenderer& ui, const TouchControls& tc, const Match& m, const Player& p, const Vec3& playerPos, float camHeading, float fps, float altitude);
};

}  // namespace br
