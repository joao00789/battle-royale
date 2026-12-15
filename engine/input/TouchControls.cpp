#include "input/TouchControls.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "core/Assets.h"
#include "math/Math.h"

namespace br {

namespace {
// layout padrao (fracao da tela, raio em dp) pensado para celular deitado (~800x360 dp)
const HudButtonCfg kDefault[kBtnCount] = {
    {0.885f, 0.66f, 46.0f},  // tiro
    {0.085f, 0.40f, 30.0f},  // tiro esquerdo (segundo botao, como no Free Fire)
    {0.950f, 0.38f, 30.0f},  // pulo
    {0.765f, 0.86f, 26.0f},  // agachar
    {0.885f, 0.915f, 21.0f}, // deitar
    {0.650f, 0.86f, 24.0f},  // recarregar
    {0.775f, 0.50f, 26.0f},  // mira (scope)
    {0.560f, 0.60f, 28.0f},  // pegar item
    {0.340f, 0.88f, 24.0f},  // curar
    {0.410f, 0.90f, 24.0f},  // arma 1
    {0.500f, 0.90f, 24.0f},  // arma 2
    {0.955f, 0.08f, 17.0f},  // editar HUD (fixo)
};
}  // namespace

TouchControls::TouchControls() {
    for (int i = 0; i < kBtnCount; ++i) { cfg_[i] = kDefault[i]; visible_[i] = true; held_[i] = false; }
    loadLayout();
}

void TouchControls::resetLayout() { for (int i = 0; i < kBtnCount; ++i) cfg_[i] = kDefault[i]; }

bool TouchControls::saveLayout() const {
    FILE* f = std::fopen(assets::writablePath("hud_layout.txt").c_str(), "w");
    if (!f) return false;
    for (int i = 0; i < kBtnCount; ++i) std::fprintf(f, "%d %.4f %.4f %.2f\n", i, cfg_[i].fx, cfg_[i].fy, cfg_[i].sizeDp);
    std::fclose(f);
    return true;
}

bool TouchControls::loadLayout() {
    FILE* f = std::fopen(assets::writablePath("hud_layout.txt").c_str(), "r");
    if (!f) return false;
    int i; float fx, fy, sz;
    while (std::fscanf(f, "%d %f %f %f", &i, &fx, &fy, &sz) == 4)
        if (i >= 0 && i < kBtnCount) cfg_[i] = {clampf(fx, 0.03f, 0.97f), clampf(fy, 0.05f, 0.95f), clampf(sz, 16.0f, 70.0f)};
    std::fclose(f);
    return true;
}

void TouchControls::layoutEditRects() {
    editRects_.clear();
    const float bw = 92.0f * dp_, bh = 34.0f * dp_, gap = 8.0f * dp_;
    float x = float(w_) * 0.5f - (4 * bw + 3 * gap) * 0.5f, y = 62.0f * dp_;
    const char* labels[4] = {"-", "+", "Restaurar", "Salvar"};
    for (int i = 0; i < 4; ++i) { editRects_.push_back({x, y, bw, bh, labels[i], i}); x += bw + gap; }
}

void TouchControls::setScreen(int width, int height, float dp) {
    w_ = width; h_ = height; dp_ = dp;
    joyR_ = 62.0f * dp;
    homeX_ = 28.0f * dp + joyR_ + 12.0f * dp;
    homeY_ = float(h_) - 28.0f * dp - joyR_;
    if (!joyActive_) { baseX_ = knobX_ = homeX_; baseY_ = knobY_ = homeY_; }
    layoutEditRects();
}

TouchControls::Pointer* TouchControls::find(int id) {
    for (Pointer& p : pointers_) if (p.id == id) return &p;
    return nullptr;
}

TouchControls::Pointer* TouchControls::alloc(int id) {
    for (Pointer& p : pointers_) if (p.id == -1) { p.id = id; p.role = Role::None; p.btn = -1; return &p; }
    return nullptr;
}

int TouchControls::hitButton(float x, float y) const {
    int best = -1; float bd = 1e9f;
    for (int b = 0; b < kBtnCount; ++b) {
        if (!shown(b)) continue;
        float d = std::hypot(x - cx(b), y - cy(b));
        if (d < radius(b) * 1.15f && d < bd) { bd = d; best = b; }
    }
    return best;
}

void TouchControls::press(int b) {
    held_[b] = true;
    switch (b) {
        case kBtnJump: qJump_ = true; break;
        case kBtnCrouch: qCrouch_ = true; break;
        case kBtnProne: qProne_ = true; break;
        case kBtnReload: qReload_ = true; break;
        case kBtnScope: qScope_ = true; break;
        case kBtnPickup: qPickup_ = true; break;
        case kBtnHeal: qHeal_ = true; break;
        case kBtnSlot1: qSlot_ = 0; break;
        case kBtnSlot2: qSlot_ = 1; break;
        default: break;
    }
}

void TouchControls::onDown(int id, float x, float y) {
    Pointer* p = alloc(id);
    if (!p) return;
    p->lastX = x; p->lastY = y;
    int b = hitButton(x, y);
    if (editing_) {
        for (const EditRect& r : editRects_)
            if (x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h) {
                if (selected_ >= 0 && r.action == 0) cfg_[selected_].sizeDp = clampf(cfg_[selected_].sizeDp - 3.0f, 16.0f, 70.0f);
                if (selected_ >= 0 && r.action == 1) cfg_[selected_].sizeDp = clampf(cfg_[selected_].sizeDp + 3.0f, 16.0f, 70.0f);
                if (r.action == 2) resetLayout();
                if (r.action == 3) { saveLayout(); editing_ = false; selected_ = -1; }
                p->role = Role::None;
                return;
            }
        if (b == kBtnEdit) { editing_ = false; selected_ = -1; loadLayout(); p->role = Role::None; return; }  // sair sem salvar
        if (b >= 0) { selected_ = b; p->role = Role::EditDrag; p->btn = b; p->offX = x - cx(b); p->offY = y - cy(b); }
        return;
    }
    if (b == kBtnEdit) { editing_ = true; selected_ = kBtnFire; p->role = Role::None; return; }
    if (b >= 0) {
        p->role = Role::Button; p->btn = b;
        press(b);
        return;
    }
    if (x < float(w_) * 0.45f && !joyActive_) {
        p->role = Role::Joystick;
        joyActive_ = true;
        baseX_ = clampf(x, joyR_ * 0.6f, float(w_));
        baseY_ = clampf(y, joyR_ * 0.6f, float(h_) - joyR_ * 0.6f);
        knobX_ = x; knobY_ = y;
        joyVX_ = joyVY_ = 0;
    } else {
        p->role = Role::Look;
    }
}

void TouchControls::onMove(int id, float x, float y) {
    Pointer* p = find(id);
    if (!p) return;
    if (p->role == Role::Joystick) {
        float dx = x - baseX_, dy = y - baseY_, len = std::sqrt(dx * dx + dy * dy);
        float k = len > joyR_ ? joyR_ / len : 1.0f;
        knobX_ = baseX_ + dx * k;
        knobY_ = baseY_ + dy * k;
        float vx = dx * k / joyR_, vy = -dy * k / joyR_;
        if (std::sqrt(vx * vx + vy * vy) < 0.1f) { vx = vy = 0; }
        joyVX_ = vx; joyVY_ = vy;
    } else if (p->role == Role::Look || (p->role == Role::Button && (p->btn == kBtnFire || p->btn == kBtnFire2))) {
        // como no Free Fire: arrastar o dedo que esta no botao de tiro tambem gira a camera (mira enquanto atira)
        lookDX_ += x - p->lastX;
        lookDY_ += y - p->lastY;
    } else if (p->role == Role::EditDrag && p->btn >= 0) {
        cfg_[p->btn].fx = clampf((x - p->offX) / float(w_), 0.03f, 0.97f);
        cfg_[p->btn].fy = clampf((y - p->offY) / float(h_), 0.05f, 0.95f);
    }
    p->lastX = x; p->lastY = y;
}

void TouchControls::onUp(int id) {
    Pointer* p = find(id);
    if (!p) return;
    if (p->role == Role::Joystick) {
        joyActive_ = false; joyVX_ = joyVY_ = 0;
        baseX_ = knobX_ = homeX_; baseY_ = knobY_ = homeY_;
    } else if (p->role == Role::Button && p->btn >= 0) {
        held_[p->btn] = false;
    }
    p->id = -1; p->role = Role::None; p->btn = -1;
}

void TouchControls::cancelAll() {
    for (Pointer& p : pointers_) { p.id = -1; p.role = Role::None; p.btn = -1; }
    for (bool& h : held_) h = false;
    joyActive_ = false; joyVX_ = joyVY_ = 0;
    baseX_ = knobX_ = homeX_; baseY_ = knobY_ = homeY_;
}

TouchState TouchControls::consume() {
    TouchState s;
    if (!editing_) {
        s.moveX = joyVX_; s.moveY = joyVY_;
        s.lookDX = lookDX_; s.lookDY = lookDY_;
        s.jump = qJump_; s.jumpHeld = held_[kBtnJump];
        s.fire = held_[kBtnFire] || held_[kBtnFire2];
        s.crouch = qCrouch_; s.prone = qProne_; s.reload = qReload_; s.scope = qScope_; s.pickup = qPickup_; s.heal = qHeal_; s.slot = qSlot_;
    }
    lookDX_ = lookDY_ = 0;
    qJump_ = qCrouch_ = qProne_ = qReload_ = qScope_ = qPickup_ = qHeal_ = false;
    qSlot_ = -1;
    return s;
}

}  // namespace br
