#pragma once
#include <vector>
#include "input/Settings.h"

namespace br {

// Botoes do HUD (estilo Free Fire). Todos (menos kEdit) podem ser movidos e redimensionados no modo de edicao.
enum HudButton { kBtnFire = 0, kBtnFire2, kBtnJump, kBtnCrouch, kBtnProne, kBtnReload, kBtnScope, kBtnPickup, kBtnHeal, kBtnSlot1, kBtnSlot2, kBtnEdit,
                 kBtnPeek, kBtnScopeSel, kBtnSettings, kBtnLobby, kBtnSprint, kBtnCount };   // olhadinha, trocar mira (ponto vermelho/2x/4x), ajustes

struct TouchState {
    float moveX = 0, moveY = 0;    // analogico: x direita, y frente (-1..1)
    float lookDX = 0, lookDY = 0;  // arrasto da camera em pixels (tela livre OU dedo em cima do botao de tiro)
    bool jump = false;             // aperto (borda); jumpHeld = segurando
    bool jumpHeld = false;
    bool fire = false;             // qualquer botao de tiro segurado
    bool crouch = false;           // borda: alterna agachar
    bool prone = false;            // borda: alterna deitar
    bool reload = false;           // borda
    bool scope = false;            // borda: alterna mira
    bool pickup = false;           // borda
    bool heal = false;             // borda
    bool peek = false;             // olhadinha segurada (camera livre, o personagem nao gira)
    bool scopeSel = false;         // borda: troca a mira (ponto vermelho -> 2x -> 4x)
    bool sprint = false;           // borda: botao CORRER (liga/desliga a corrida)
    int slot = -1;                 // borda: 0 ou 1 = trocar para a arma do slot; -1 nenhum
};

struct HudButtonCfg { float fx, fy, sizeDp; };  // centro como fracao da tela e raio em dp

// Toque multiponto: analogico flutuante (esquerda), arrastar a camera (resto da tela), botoes e modo de edicao do layout.
// Botao de tiro movel: no modo de edicao (botao de engrenagem) o jogador arrasta cada botao para onde quiser, muda o tamanho
// com +/- e salva; a posicao fica gravada no aparelho (hud_layout.txt) e volta na proxima abertura.
class TouchControls {
public:
    struct EditRect { float x, y, w, h; const char* label; int action; };  // action: 0 menos, 1 mais, 2 restaurar, 3 salvar
    // linha da tela de ajustes: rotulo + valor + barra (-  barra  +). index 0..5 = sensibilidades
    struct SettingsRow { int index; const char* label; int maxv; float lx, ly, vx, tx0, tx1, ty, bs, minusX, plusX, top, bottom; };

    TouchControls();
    void setScreen(int width, int height, float dp);
    void onDown(int id, float x, float y);
    void onMove(int id, float x, float y);
    void onUp(int id);
    void cancelAll();
    TouchState consume();

    // layout / botoes
    float cx(int b) const { return cfg_[b].fx * float(w_); }
    float cy(int b) const { return cfg_[b].fy * float(h_); }
    float radius(int b) const { return cfg_[b].sizeDp * dp_; }
    bool shown(int b) const { return editing_ || visible_[b]; }
    bool held(int b) const { return held_[b]; }
    void setVisible(int b, bool v) { visible_[b] = v; }
    bool editing() const { return editing_; }
    int selected() const { return selected_; }
    const std::vector<EditRect>& editRects() const { return editRects_; }
    const HudButtonCfg& config(int b) const { return cfg_[b]; }
    HudButtonCfg& configMutable(int b) { return cfg_[b]; }
    void resetLayout();
    bool saveLayout() const;
    bool loadLayout();

    // ---- lobby: so toques simples (tap) e arrasto horizontal (girar o personagem)
    void setLobbyMode(bool on);
    bool lobbyMode() const { return lobbyMode_; }
    bool takeTap(float& x, float& y);   // proximo toque simples pendente
    float takeLobbyDrag() { float d = lobbyDragDX_; lobbyDragDX_ = 0; return d; }
    bool lobbyHeld() const { return lobbyHeld_; }
    // pedido de sair da partida (botao "Sair da partida" dos ajustes ou botao LOBBY ao morrer)
    bool takeLeaveRequest() { bool r = leaveRequested_; leaveRequested_ = false; return r; }

    // tela de ajustes (sensibilidade 0-200)
    bool settingsOpen() const { return settingsOpen_; }
    // minimapa tocavel: centro/raio em dp a partir do canto superior esquerdo (mesmos valores usados para desenhar)
    static constexpr float kMinimapCenterDp = 72.0f, kMinimapRadiusDp = 58.0f;
    void setMapButton(bool on) { mapButton_ = on; }
    bool takeMapOpen() { bool r = qMap_; qMap_ = false; return r; }
    const GameSettings& settings() const { return settings_; }
    GameSettings& settingsMutable() { return settings_; }
    const std::vector<SettingsRow>& settingsRows() const { return rows_; }
    const std::vector<EditRect>& panelButtons() const { return panelBtns_; }
    void panelRect(float& x, float& y, float& w, float& h) const { x = panelX_; y = panelY_; w = panelW_; h = panelH_; }
    int rowValue(int row) const;
    void setRowValue(int row, int v);
    void openSettings() { settingsOpen_ = true; }

    // analogico
    bool joyActive() const { return joyActive_; }
    float joyBaseX() const { return baseX_; }
    float joyBaseY() const { return baseY_; }
    float joyKnobX() const { return knobX_; }
    float joyKnobY() const { return knobY_; }
    float joyRadius() const { return joyR_; }
    float dp() const { return dp_; }
    int width() const { return w_; }
    int height() const { return h_; }

private:
    enum class Role { None, Joystick, Look, Button, EditDrag, Slider };
    struct Pointer { int id = -1; Role role = Role::None; int btn = -1; float lastX = 0, lastY = 0, offX = 0, offY = 0, startX = 0, startY = 0; bool moved = false; };

    Pointer* find(int id);
    Pointer* alloc(int id);
    int hitButton(float x, float y) const;
    void press(int b);
    void layoutEditRects();
    void layoutSettings();
    void sliderFromX(int row, float x);

    static constexpr int kMaxPointers = 10;
    Pointer pointers_[kMaxPointers];
    HudButtonCfg cfg_[kBtnCount];
    bool visible_[kBtnCount], held_[kBtnCount];
    std::vector<EditRect> editRects_;
    int w_ = 1, h_ = 1, selected_ = -1;
    float dp_ = 1.0f, joyR_ = 60.0f;
    float homeX_ = 0, homeY_ = 0, baseX_ = 0, baseY_ = 0, knobX_ = 0, knobY_ = 0;
    bool joyActive_ = false, editing_ = false;
    float joyVX_ = 0, joyVY_ = 0, lookDX_ = 0, lookDY_ = 0;
    GameSettings settings_;
    std::vector<SettingsRow> rows_;
    std::vector<EditRect> panelBtns_;
    float panelX_ = 0, panelY_ = 0, panelW_ = 0, panelH_ = 0;
    bool settingsOpen_ = false, qScopeSel_ = false, lobbyMode_ = false, leaveRequested_ = false, lobbyHeld_ = false;
    std::vector<float> taps_;
    float lobbyDragDX_ = 0.0f;
    bool qJump_ = false, qCrouch_ = false, qProne_ = false, qReload_ = false, qScope_ = false, qPickup_ = false, qHeal_ = false, qSprint_ = false, qMap_ = false, mapButton_ = false;
    int qSlot_ = -1;
};

}  // namespace br
