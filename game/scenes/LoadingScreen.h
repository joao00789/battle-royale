#pragma once
#include <string>
#include "renderer/UiRenderer.h"

namespace br {

// Tela de carregamento (abertura do jogo e inicio da partida): fundo em "cover", logo, barra de progresso, porcentagem e dicas.
// Layout em coordenadas da imagem de referencia (1672x941), escalado por u = altura/941 e centrado na horizontal.
class LoadingScreen {
public:
    static constexpr int kTipCount = 8;
    static const char* tip(int i);
    // bgTex: 2 = abertura, 3 = partida (ver UiRenderer::image). progress 0..1. alpha < 1 = desvanecendo.
    static void draw(UiRenderer& ui, int W, int H, int bgTex, float progress, const std::string& label, int tipIndex, float alpha, float time);
};

}  // namespace br
