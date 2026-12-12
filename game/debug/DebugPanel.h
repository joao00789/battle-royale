#pragma once
#include <string>
#include "camera/Camera.h"
#include "renderer/UiRenderer.h"
#include "world/MapEdit.h"

namespace br {

// Painel debug dentro do jogo: editor de mapa (relevo e cor do chao). O botao DEBUG fica no canto superior direito.
// Modo PINTAR: tocar/arrastar no mundo aplica a ferramenta escolhida onde o dedo toca o terreno.
class DebugPanel {
public:
    enum class Action { None, Undo, Clear, Save, Share };

    void setScreen(int w, int h, float dp);
    void setCamera(const CameraParams& c) { cam_ = c; }
    bool onDown(int id, float x, float y);  // true = o painel usou este toque (nao repassar ao jogo)
    bool onMove(int id, float x, float y);
    bool onUp(int id);
    void cancelAll();
    void update(float dt);
    void draw(UiRenderer& ui) const;

    // saidas lidas pela cena a cada quadro
    bool takeDirty(mapedit::Rect& r);   // terreno que precisa ser refeito
    bool takeStrokeEnded();             // terminou uma alteracao: refazer agua e minimapa
    Action takeAction();
    float yawDir() const { return holdL_ ? -1.0f : holdR_ ? 1.0f : 0.0f; }
    float zoomDir() const { return holdIn_ ? -1.0f : holdOut_ ? 1.0f : 0.0f; }
    bool flying() const { return flying_; }
    float speedMul() const { return speed_; }
    float flyVert() const { return holdUp_ ? 1.0f : holdDown_ ? -1.0f : 0.0f; }
    void setMessage(const std::string& m) { msg_ = m; msgT_ = 7.0f; }

private:
    struct Own { int id = -1; int kind = 0; int btn = -1; };  // kind: 1 = botao, 2 = pintura
    struct Box { float x, y, w, h; };

    Box cellBox(int row, int col, int span) const;
    bool hit(const Box& b, float x, float y) const { return x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h; }
    Box toggleBox() const;
    Box panelBox() const;
    Box sideBox() const;
    void press(int btn);
    bool pick(float sx, float sy, float& wx, float& wz, float& dist) const;
    void addPoint(float sx, float sy, bool first);
    void endStroke();
    Own* findOwn(int id);

    CameraParams cam_;
    int w_ = 1, h_ = 1;
    float dp_ = 1;
    bool open_ = false, paint_ = false;
    int tool_ = 0;
    float radius_ = 20, strength_ = 1, height_ = 15;
    Own own_[8];
    bool flying_ = false, holdUp_ = false, holdDown_ = false;
    float speed_ = 1.0f;
    bool holdL_ = false, holdR_ = false, holdIn_ = false, holdOut_ = false;
    mapedit::Op op_;
    bool stroking_ = false, single_ = false;
    float lastX_ = 0, lastZ_ = 0;
    float ringX_ = 0, ringY_ = 0, ringR_ = 0, hitY_ = 0, hitX_ = 0, hitZ_ = 0;
    mapedit::Rect dirty_;
    bool strokeEnded_ = false;
    Action action_ = Action::None;
    float clearArm_ = 0;
    std::string msg_;
    float msgT_ = 0;
};

}  // namespace br
