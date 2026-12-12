#include "input/TouchControls.h"
#include "math/Math.h"
#include <algorithm>
#include <cmath>

namespace br {

void TouchControls::setScreen(int width, int height, float dp) {
    w_ = width; h_ = height; dp_ = dp;
    joyR_ = 62.0f * dp; jumpR_ = 42.0f * dp; runR_ = 30.0f * dp;
    const float margin = 28.0f * dp;
    homeX_ = margin + joyR_ + 12.0f * dp;
    homeY_ = float(h_) - margin - joyR_;
    jumpX_ = float(w_) - margin - jumpR_;
    jumpY_ = float(h_) - margin - jumpR_;
    runX_ = jumpX_ - jumpR_ - runR_ - 14.0f * dp;
    runY_ = jumpY_ + jumpR_ - runR_ - 4.0f * dp;
    if (!joyActive_) { baseX_ = knobX_ = homeX_; baseY_ = knobY_ = homeY_; }
}

TouchControls::Pointer* TouchControls::find(int id) {
    for (Pointer& p : pointers_) if (p.id == id) return &p;
    return nullptr;
}

TouchControls::Pointer* TouchControls::alloc(int id) {
    for (Pointer& p : pointers_) if (p.id == -1) { p.id = id; p.role = Role::None; return &p; }
    return nullptr;
}

void TouchControls::onDown(int id, float x, float y) {
    Pointer* p = alloc(id);
    if (!p) return;
    p->lastX = x; p->lastY = y;
    if (std::hypot(x - jumpX_, y - jumpY_) < jumpR_ * 1.2f) {
        p->role = Role::Jump; jumpQueued_ = true; jumpHeld_ = true;
    } else if (std::hypot(x - runX_, y - runY_) < runR_ * 1.3f) {
        p->role = Role::Run; runOn_ = !runOn_;
    } else if (x < float(w_) * 0.45f && !joyActive_) {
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
        float mag = std::sqrt(vx * vx + vy * vy);
        if (mag < 0.1f) { vx = vy = 0; }
        joyVX_ = vx; joyVY_ = vy;
    } else if (p->role == Role::Look) {
        lookDX_ += x - p->lastX;
        lookDY_ += y - p->lastY;
    }
    p->lastX = x; p->lastY = y;
}

void TouchControls::onUp(int id) {
    Pointer* p = find(id);
    if (!p) return;
    if (p->role == Role::Joystick) {
        joyActive_ = false; joyVX_ = joyVY_ = 0;
        baseX_ = knobX_ = homeX_; baseY_ = knobY_ = homeY_;
    } else if (p->role == Role::Jump) {
        jumpHeld_ = false;
    }
    p->id = -1;
    p->role = Role::None;
}

void TouchControls::cancelAll() {
    for (Pointer& p : pointers_) { p.id = -1; p.role = Role::None; }
    joyActive_ = false; jumpHeld_ = false; joyVX_ = joyVY_ = 0;
    baseX_ = knobX_ = homeX_; baseY_ = knobY_ = homeY_;
}

TouchState TouchControls::consume() {
    TouchState s;
    s.moveX = joyVX_; s.moveY = joyVY_;
    s.lookDX = lookDX_; s.lookDY = lookDY_;
    s.jump = jumpQueued_ || jumpHeld_;
    s.run = runOn_;
    lookDX_ = lookDY_ = 0;
    jumpQueued_ = false;
    return s;
}

void TouchControls::draw(UiRenderer& ui) const {
    // analogico
    ui.disc(baseX_, baseY_, joyR_, Color{1, 1, 1, joyActive_ ? 0.16f : 0.10f});
    ui.disc(baseX_, baseY_, joyR_, Color{1, 1, 1, 0.38f}, 0.05f);
    ui.disc(knobX_, knobY_, joyR_ * 0.42f, Color{1, 1, 1, joyActive_ ? 0.55f : 0.30f});
    // pulo
    ui.disc(jumpX_, jumpY_, jumpR_, Color{1, 1, 1, jumpHeld_ ? 0.45f : 0.22f});
    ui.disc(jumpX_, jumpY_, jumpR_, Color{1, 1, 1, 0.5f}, 0.05f);
    ui.chevron(jumpX_, jumpY_, jumpR_ * 0.9f, Color{1, 1, 1, 0.95f}, false);
    // correr (ligado = laranja)
    Color runCol = runOn_ ? Color{1.0f, 0.62f, 0.18f, 0.60f} : Color{1, 1, 1, 0.22f};
    ui.disc(runX_, runY_, runR_, runCol);
    ui.disc(runX_, runY_, runR_, Color{1, 1, 1, 0.5f}, 0.06f);
    ui.chevron(runX_, runY_, runR_ * 0.9f, Color{1, 1, 1, 0.95f}, true);
}

}  // namespace br
