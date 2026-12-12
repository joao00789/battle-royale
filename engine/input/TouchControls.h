#pragma once
#include "renderer/UiRenderer.h"

namespace br {

struct TouchState {
    float moveX = 0, moveY = 0;  // analogico: x direita, y frente (-1..1)
    float lookDX = 0, lookDY = 0;  // arrasto da camera em pixels desde o ultimo quadro
    bool jump = false;
    bool run = false;
};

// HUD mobile multitoque: analogico virtual (lado esquerdo), arrastar a camera (lado direito),
// botao de pulo e botao de corrida (liga/desliga).
class TouchControls {
public:
    void setScreen(int width, int height, float dp);
    void onDown(int id, float x, float y);
    void onMove(int id, float x, float y);
    void onUp(int id);
    void cancelAll();
    TouchState consume();
    void draw(UiRenderer& ui) const;

private:
    enum class Role { None, Joystick, Look, Jump, Run };
    struct Pointer { int id = -1; Role role = Role::None; float lastX = 0, lastY = 0; };

    Pointer* find(int id);
    Pointer* alloc(int id);

    static constexpr int kMaxPointers = 10;
    Pointer pointers_[kMaxPointers];
    int w_ = 1, h_ = 1;
    float dp_ = 1.0f;
    float joyR_ = 60, jumpR_ = 40, runR_ = 30;
    float jumpX_ = 0, jumpY_ = 0, runX_ = 0, runY_ = 0;
    float homeX_ = 0, homeY_ = 0;      // posicao padrao do analogico
    float baseX_ = 0, baseY_ = 0;      // base atual (analogico flutuante)
    float knobX_ = 0, knobY_ = 0;
    bool joyActive_ = false, jumpHeld_ = false;
    float joyVX_ = 0, joyVY_ = 0;
    float lookDX_ = 0, lookDY_ = 0;
    bool jumpQueued_ = false, runOn_ = false;
};

}  // namespace br
