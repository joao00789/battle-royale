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
    {0.800f, 0.28f, 22.0f},  // olhadinha
    {0.690f, 0.50f, 20.0f},  // trocar mira
    {0.905f, 0.08f, 17.0f},  // ajustes
    {0.500f, 0.60f, 28.0f},  // voltar ao lobby (so aparece ao morrer)
    {0.640f, 0.70f, 22.0f},  // correr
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
    settings_.load();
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

void TouchControls::layoutSettings() {
    rows_.clear(); panelBtns_.clear();
    const float d = dp_;
    panelX_ = float(w_) * 0.05f; panelY_ = float(h_) * 0.06f; panelW_ = float(w_) * 0.90f; panelH_ = float(h_) * 0.88f;
    const float pad = 14.0f * d, topY = panelY_ + 46.0f * d, footH = 46.0f * d;
    const float rowsH = panelH_ - 46.0f * d - footH - 6.0f * d;
    const float rowH = rowsH / 3.0f, colW = (panelW_ - 3.0f * pad) * 0.5f;
    static const char* labels[6] = {"Geral", "Ponto vermelho", "Mira 2x", "Mira 4x", "AWM (sniper)", "Olhadinha"};
    for (int i = 0; i < 6; ++i) {
        int col = i < 3 ? 0 : 1, r = i % 3;
        float cx0 = panelX_ + pad + col * (colW + pad), cy0 = topY + r * rowH;
        SettingsRow row;
        row.index = i; row.label = labels[i]; row.maxv = GameSettings::kMaxSens;
        row.lx = cx0 + 4.0f * d; row.ly = cy0 + 4.0f * d; row.vx = cx0 + colW - 4.0f * d;
        row.bs = 30.0f * d; row.ty = cy0 + rowH * 0.66f;
        row.minusX = cx0 + 4.0f * d + row.bs * 0.5f; row.plusX = cx0 + colW - 4.0f * d - row.bs * 0.5f;
        row.tx0 = row.minusX + row.bs * 0.5f + 10.0f * d; row.tx1 = row.plusX - row.bs * 0.5f - 10.0f * d;
        row.top = cy0; row.bottom = cy0 + rowH;
        rows_.push_back(row);
    }
    float bw = 150.0f * d, bh = 34.0f * d, by = panelY_ + panelH_ - footH + 4.0f * d;
    float bx = panelX_ + panelW_ - pad - bw;
    panelBtns_.push_back({bx, by, bw, bh, "Salvar e fechar", 1});
    panelBtns_.push_back({bx - bw - 10.0f * d, by, bw, bh, "Restaurar", 0});
    if (!lobbyMode_) panelBtns_.push_back({bx - 2.0f * (bw + 10.0f * d) - 20.0f * d, by, bw + 20.0f * d, bh, "Sair da partida", 2});
}

int TouchControls::rowValue(int row) const { return settings_.sens[row]; }

void TouchControls::setRowValue(int row, int v) {
    if (row < 0 || row > 5) return;
    settings_.sens[row] = std::min(std::max(v, 0), GameSettings::kMaxSens);
}

void TouchControls::sliderFromX(int row, float x) {
    const SettingsRow& r = rows_[size_t(row)];
    float t = clampf((x - r.tx0) / std::max(1.0f, r.tx1 - r.tx0), 0.0f, 1.0f);
    setRowValue(row, int(t * float(r.maxv) + 0.5f));
}

void TouchControls::setScreen(int width, int height, float dp) {
    w_ = width; h_ = height; dp_ = dp;
    joyR_ = 62.0f * dp;
    homeX_ = 28.0f * dp + joyR_ + 12.0f * dp;
    homeY_ = float(h_) - 28.0f * dp - joyR_;
    if (!joyActive_) { baseX_ = knobX_ = homeX_; baseY_ = knobY_ = homeY_; }
    layoutEditRects();
    layoutSettings();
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
        case kBtnScopeSel: qScopeSel_ = true; break;
        case kBtnLobby: leaveRequested_ = true; break;
        case kBtnSprint: qSprint_ = true; break;
        case kBtnSlot1: qSlot_ = 0; break;
        case kBtnSlot2: qSlot_ = 1; break;
        default: break;
    }
}

void TouchControls::onDown(int id, float x, float y) {
    Pointer* p = alloc(id);
    if (!p) return;
    p->lastX = x; p->lastY = y;
    if (settingsOpen_) {   // tela de ajustes: so ela recebe toques
        for (const EditRect& r : panelBtns_)
            if (x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h) {
                if (r.action == 0) settings_.reset();
                else if (r.action == 2) { settings_.save(); settingsOpen_ = false; leaveRequested_ = true; }
                else { settings_.save(); settingsOpen_ = false; }
                p->role = Role::None; return;
            }
        for (const SettingsRow& r : rows_) {
            if (y < r.top || y > r.bottom) continue;
            if (std::hypot(x - r.minusX, y - r.ty) < r.bs * 0.7f) { setRowValue(r.index, rowValue(r.index) - 5); p->role = Role::None; return; }
            if (std::hypot(x - r.plusX, y - r.ty) < r.bs * 0.7f) { setRowValue(r.index, rowValue(r.index) + 5); p->role = Role::None; return; }
            if (x >= r.tx0 - 14.0f * dp_ && x <= r.tx1 + 14.0f * dp_ && std::fabs(y - r.ty) < 22.0f * dp_) {
                p->role = Role::Slider; p->btn = r.index; sliderFromX(r.index, x); return;
            }
        }
        p->role = Role::None;
        return;
    }
    if (lobbyMode_) {   // lobby: toque simples ou arrasto horizontal
        p->role = Role::Look; p->startX = x; p->startY = y; p->moved = false; lobbyHeld_ = true;
        return;
    }
    int b = hitButton(x, y);
    if (b == kBtnSettings && !editing_) { settingsOpen_ = true; p->role = Role::None; cancelAll(); return; }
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
    if (b < 0 && mapButton_ && std::hypot(x - kMinimapCenterDp * dp_, y - kMinimapCenterDp * dp_) < kMinimapRadiusDp * dp_) { qMap_ = true; p->role = Role::None; return; }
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
    } else if (lobbyMode_ && p->role == Role::Look) {
        if (std::hypot(x - p->startX, y - p->startY) > 14.0f * dp_) p->moved = true;
        lobbyDragDX_ += x - p->lastX;
    } else if (p->role == Role::Look || (p->role == Role::Button && (p->btn == kBtnFire || p->btn == kBtnFire2 || p->btn == kBtnPeek))) {
        // como no Free Fire: arrastar o dedo que esta no botao de tiro tambem gira a camera (mira enquanto atira)
        lookDX_ += x - p->lastX;
        lookDY_ += y - p->lastY;
    } else if (p->role == Role::Slider && p->btn >= 0) {
        sliderFromX(p->btn, x);
    } else if (p->role == Role::EditDrag && p->btn >= 0) {
        cfg_[p->btn].fx = clampf((x - p->offX) / float(w_), 0.03f, 0.97f);
        cfg_[p->btn].fy = clampf((y - p->offY) / float(h_), 0.05f, 0.95f);
    }
    p->lastX = x; p->lastY = y;
}

void TouchControls::onUp(int id) {
    Pointer* p = find(id);
    if (!p) return;
    if (lobbyMode_ && p->role == Role::Look) { if (!p->moved) { taps_.push_back(p->startX); taps_.push_back(p->startY); } lobbyHeld_ = false; }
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

void TouchControls::setLobbyMode(bool on) {
    if (lobbyMode_ == on) return;
    cancelAll();
    lobbyMode_ = on; taps_.clear(); lobbyDragDX_ = 0.0f; lobbyHeld_ = false;
    layoutSettings();
}

bool TouchControls::takeTap(float& x, float& y) {
    if (taps_.size() < 2) return false;
    x = taps_[0]; y = taps_[1];
    taps_.erase(taps_.begin(), taps_.begin() + 2);
    return true;
}

TouchState TouchControls::consume() {
    TouchState s;
    if (!editing_ && !settingsOpen_ && !lobbyMode_) {
        s.moveX = joyVX_; s.moveY = joyVY_;
        s.lookDX = lookDX_; s.lookDY = lookDY_;
        s.jump = qJump_; s.jumpHeld = held_[kBtnJump];
        s.fire = held_[kBtnFire] || held_[kBtnFire2];
        s.peek = held_[kBtnPeek]; s.scopeSel = qScopeSel_; s.sprint = qSprint_;
        s.crouch = qCrouch_; s.prone = qProne_; s.reload = qReload_; s.scope = qScope_; s.pickup = qPickup_; s.heal = qHeal_; s.slot = qSlot_;
    }
    lookDX_ = lookDY_ = 0;
    qScopeSel_ = false; qSprint_ = false;
    qJump_ = qCrouch_ = qProne_ = qReload_ = qScope_ = qPickup_ = qHeal_ = false;
    qSlot_ = -1;
    return s;
}

}  // namespace br
