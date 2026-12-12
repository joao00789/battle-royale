#include "debug/DebugPanel.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "world/World.h"

namespace br {

namespace {
enum Id { kModeBtn = 20, kRadiusM, kRadiusP, kStrengthM, kStrengthP, kHeightM, kHeightP, kUndo, kClear, kSave, kShare, kRotL, kRotR, kZoomIn, kZoomOut, kFly = 60, kUp, kDown, kSpdM, kSpdVal, kSpdP, kToggle = 99 };
struct Cell { int id, row, col, span; const char* label; };
// ids 0..9 = ferramentas, na mesma ordem de mapedit::Tool
const Cell kCells[] = {
    {0, 0, 0, 1, "SUBIR"}, {1, 0, 1, 1, "BAIXAR"}, {2, 0, 2, 1, "MONTANHA"},
    {3, 1, 0, 1, "APLANAR"}, {4, 1, 1, 1, "SUAVIZAR"}, {5, 1, 2, 1, "GRAMA"},
    {6, 2, 0, 1, "AREIA"}, {7, 2, 1, 1, "ROCHA"}, {8, 2, 2, 1, "TRILHA"},
    {9, 3, 0, 1, "SEM COR"}, {kModeBtn, 3, 1, 2, ""},
    {kRadiusM, 4, 0, 1, "-"}, {kRadiusP, 4, 2, 1, "+"},
    {kStrengthM, 5, 0, 1, "-"}, {kStrengthP, 5, 2, 1, "+"},
    {kHeightM, 6, 0, 1, "-"}, {kHeightP, 6, 2, 1, "+"},
    {kUndo, 7, 0, 1, "DESFAZER"}, {kClear, 7, 1, 1, "LIMPAR"}, {kSave, 7, 2, 1, "SALVAR"},
    {kRotL, 8, 0, 1, "<"}, {kRotR, 8, 1, 1, ">"}, {kShare, 8, 2, 1, "ENVIAR"},
    {kZoomIn, 9, 0, 1, "ZOOM +"}, {kZoomOut, 9, 1, 1, "ZOOM -"},
    // coluna da esquerda: voo e velocidade (col = -1)
    {kFly, 0, -1, 1, "VOAR"}, {kUp, 1, -1, 1, "SOBE"}, {kDown, 2, -1, 1, "DESCE"},
    {kSpdM, 3, -1, 1, "VEL -"}, {kSpdVal, 4, -1, 1, ""}, {kSpdP, 5, -1, 1, "VEL +"},
};
constexpr int kRows = 10;
}  // namespace

void DebugPanel::setScreen(int w, int h, float dp) { w_ = w; h_ = h; dp_ = dp; }

DebugPanel::Box DebugPanel::toggleBox() const { return {float(w_) - 84.0f * dp_, 8.0f * dp_, 76.0f * dp_, 28.0f * dp_}; }

DebugPanel::Box DebugPanel::panelBox() const {
    const float pw = 3 * 96.0f * dp_ + 2 * 3.0f * dp_ + 12.0f * dp_;
    const float ph = kRows * 27.0f * dp_ + 44.0f * dp_;
    return {float(w_) - pw - 8.0f * dp_, 40.0f * dp_, pw, ph};
}

DebugPanel::Box DebugPanel::sideBox() const {
    const Box p = panelBox();
    const float w = 96.0f * dp_ + 12.0f * dp_;
    return {p.x - w - 4.0f * dp_, p.y, w, 6 * 27.0f * dp_ + 9.0f * dp_};
}

DebugPanel::Box DebugPanel::cellBox(int row, int col, int span) const {
    const Box p = panelBox();
    const float cw = 96.0f * dp_, ch = 24.0f * dp_, gap = 3.0f * dp_;
    if (col < 0) { const Box sd = sideBox(); return {sd.x + 6.0f * dp_, sd.y + 6.0f * dp_ + float(row) * (ch + gap), cw, ch}; }
    return {p.x + 6.0f * dp_ + float(col) * (cw + gap), p.y + 6.0f * dp_ + float(row) * (ch + gap), float(span) * cw + float(span - 1) * gap, ch};
}

DebugPanel::Own* DebugPanel::findOwn(int id) {
    for (Own& o : own_) if (o.id == id) return &o;
    return nullptr;
}

bool DebugPanel::pick(float sx, float sy, float& wx, float& wz, float& dist) const {
    const float t = std::tan(cam_.fovY * 0.5f), asp = float(w_) / float(h_);
    const float nx = 2.0f * sx / float(w_) - 1.0f, ny = 1.0f - 2.0f * sy / float(h_);
    const Vec3 d = normalize(cam_.forward + cam_.right * (nx * t * asp) + cam_.up * (ny * t));
    auto below = [&](float s) {
        Vec3 p = cam_.pos + d * s;
        return p.y < std::max(World::height(p.x, p.z), 0.0f);
    };
    float prev = 0.0f;
    for (float s = 0.5f; s < 1100.0f; s += 0.8f + s * 0.012f) {
        Vec3 p = cam_.pos + d * s;
        if (std::fabs(p.x) > 660.0f || std::fabs(p.z) > 660.0f) { prev = s; continue; }
        if (below(s)) {
            float lo = prev, hi = s;
            for (int k = 0; k < 14; ++k) { float mid = 0.5f * (lo + hi); if (below(mid)) hi = mid; else lo = mid; }
            Vec3 q = cam_.pos + d * hi;
            wx = q.x; wz = q.z; dist = hi;
            return std::fabs(wx) < 640.0f && std::fabs(wz) < 640.0f;
        }
        prev = s;
    }
    return false;
}

void DebugPanel::addPoint(float sx, float sy, bool first) {
    float wx, wz, dist;
    if (!pick(sx, sy, wx, wz, dist)) return;
    hitX_ = wx; hitZ_ = wz; hitY_ = std::max(World::height(wx, wz), 0.0f);
    ringX_ = sx; ringY_ = sy;
    ringR_ = radius_ * (float(h_) * 0.5f) / (std::tan(cam_.fovY * 0.5f) * dist);
    if (!first && std::hypot(wx - lastX_, wz - lastZ_) < radius_ * 0.3f) return;
    lastX_ = wx; lastZ_ = wz;
    op_.pts.push_back(std::round(wx * 10.0f) / 10.0f);
    op_.pts.push_back(std::round(wz * 10.0f) / 10.0f);
    mapedit::dab(op_, op_.pts[op_.pts.size() - 2], op_.pts.back(), dirty_);
}

void DebugPanel::endStroke() {
    if (!stroking_) return;
    stroking_ = false;
    if (!op_.pts.empty()) {
        mapedit::commit(op_);
        strokeEnded_ = true;
    }
}

void DebugPanel::press(int b) {
    if (b >= 0 && b < mapedit::kToolCount) { tool_ = b; paint_ = true; return; }
    switch (b) {
        case kModeBtn: paint_ = !paint_; break;
        case kRadiusM: radius_ = std::max(3.0f, radius_ - 5.0f); break;
        case kRadiusP: radius_ = std::min(120.0f, radius_ + 5.0f); break;
        case kStrengthM: strength_ = std::max(0.1f, strength_ - 0.1f); break;
        case kStrengthP: strength_ = std::min(3.0f, strength_ + 0.1f); break;
        case kHeightM: height_ = std::max(-30.0f, height_ - 2.5f); break;
        case kHeightP: height_ = std::min(80.0f, height_ + 2.5f); break;
        case kUndo: action_ = Action::Undo; break;
        case kClear:
            if (clearArm_ > 0.0f) { action_ = Action::Clear; clearArm_ = 0.0f; }
            else { clearArm_ = 3.0f; setMessage("TOQUE DE NOVO EM LIMPAR PARA APAGAR TUDO"); }
            break;
        case kSave: action_ = Action::Save; break;
        case kShare: action_ = Action::Share; break;
        case kRotL: holdL_ = true; break;
        case kRotR: holdR_ = true; break;
        case kZoomIn: holdIn_ = true; break;
        case kZoomOut: holdOut_ = true; break;
        case kFly: flying_ = !flying_; setMessage(flying_ ? "VOO LIGADO: SOBE/DESCE MUDAM A ALTURA" : "VOO DESLIGADO"); break;
        case kUp: holdUp_ = true; break;
        case kDown: holdDown_ = true; break;
        case kSpdM: speed_ = std::max(0.5f, speed_ - 0.5f); break;
        case kSpdP: speed_ = std::min(10.0f, speed_ + 0.5f); break;
        default: break;
    }
}

bool DebugPanel::onDown(int id, float x, float y) {
    Own* o = nullptr;
    for (Own& c : own_) if (c.id == -1) { o = &c; break; }
    if (!o) return false;
    if (hit(toggleBox(), x, y)) {
        open_ = !open_;
        if (!open_) { paint_ = false; cancelAll(); }
        *o = {id, 1, kToggle};
        return true;
    }
    if (!open_) return false;
    if (hit(panelBox(), x, y) || hit(sideBox(), x, y)) {
        int found = -1;
        for (const Cell& c : kCells) if (hit(cellBox(c.row, c.col, c.span), x, y)) found = c.id;
        *o = {id, 1, found};
        if (found >= 0) press(found);
        return true;
    }
    const bool joyZone = x < float(w_) * 0.30f && y > float(h_) * 0.45f;  // analogico continua livre
    if (paint_ && !joyZone && !stroking_) {
        *o = {id, 2, -1};
        op_ = mapedit::Op();
        op_.tool = tool_; op_.radius = radius_; op_.strength = strength_; op_.height = height_;
        stroking_ = true;
        single_ = (tool_ == mapedit::kMountain);
        addPoint(x, y, true);
        if (single_ && !op_.pts.empty()) endStroke();
        return true;
    }
    return false;
}

bool DebugPanel::onMove(int id, float x, float y) {
    Own* o = findOwn(id);
    if (!o) return false;
    if (o->kind == 2 && stroking_ && !single_) addPoint(x, y, false);
    return true;
}

bool DebugPanel::onUp(int id) {
    Own* o = findOwn(id);
    if (!o) return false;
    if (o->kind == 2) endStroke();
    else if (o->btn == kRotL) holdL_ = false;
    else if (o->btn == kRotR) holdR_ = false;
    else if (o->btn == kZoomIn) holdIn_ = false;
    else if (o->btn == kZoomOut) holdOut_ = false;
    else if (o->btn == kUp) holdUp_ = false;
    else if (o->btn == kDown) holdDown_ = false;
    o->id = -1;
    return true;
}

void DebugPanel::cancelAll() {
    endStroke();
    for (Own& o : own_) o.id = -1;
    holdL_ = holdR_ = holdIn_ = holdOut_ = holdUp_ = holdDown_ = false;
}

void DebugPanel::update(float dt) {
    if (msgT_ > 0.0f) msgT_ -= dt;
    if (clearArm_ > 0.0f) clearArm_ -= dt;
}

bool DebugPanel::takeDirty(mapedit::Rect& r) {
    if (!dirty_.valid()) return false;
    r = dirty_;
    dirty_ = mapedit::Rect();
    return true;
}

bool DebugPanel::takeStrokeEnded() { bool e = strokeEnded_; strokeEnded_ = false; return e; }

DebugPanel::Action DebugPanel::takeAction() { Action a = action_; action_ = Action::None; return a; }

void DebugPanel::draw(UiRenderer& ui) const {
    const float unit = 1.9f * dp_;
    auto label = [&](const Box& b, const std::string& s, const Color& fg) {
        ui.text(b.x + (b.w - UiRenderer::textWidth(s, unit)) * 0.5f, b.y + (b.h - 7.0f * unit) * 0.5f, unit, s, fg);
    };
    const Color white{1, 1, 1, 1};
    // botao DEBUG / X
    {
        Box t = toggleBox();
        ui.rect(t.x, t.y, t.w, t.h, open_ ? Color{0.75f, 0.22f, 0.2f, 0.9f} : Color{0.1f, 0.12f, 0.16f, 0.75f});
        label(t, open_ ? "FECHAR" : "DEBUG", white);
    }
    if (!open_) return;
    // marcador do pincel no ponto tocado
    if (stroking_) {
        ui.disc(ringX_, ringY_, std::max(ringR_, 6.0f * dp_), Color{1, 1, 1, 0.9f}, 0.06f);
        ui.disc(ringX_, ringY_, 3.0f * dp_, Color{1, 0.9f, 0.2f, 1});
    }
    const Box p = panelBox();
    ui.rect(p.x, p.y, p.w, p.h, Color{0.05f, 0.07f, 0.1f, 0.86f});
    const Box sd = sideBox();
    ui.rect(sd.x, sd.y, sd.w, sd.h, Color{0.05f, 0.07f, 0.1f, 0.86f});
    char buf[64];
    for (const Cell& c : kCells) {
        Box b = cellBox(c.row, c.col, c.span);
        Color bg{0.2f, 0.26f, 0.34f, 0.95f};
        if (c.id < mapedit::kToolCount && c.id == tool_) bg = Color{0.18f, 0.56f, 0.36f, 1};
        if (c.id == kSave || c.id == kShare) bg = Color{0.23f, 0.43f, 0.82f, 1};
        if (c.id == kClear && clearArm_ > 0.0f) bg = Color{0.8f, 0.2f, 0.2f, 1};
        if ((c.id == kRotL && holdL_) || (c.id == kRotR && holdR_) || (c.id == kZoomIn && holdIn_) || (c.id == kZoomOut && holdOut_)) bg = Color{0.18f, 0.56f, 0.36f, 1};
        if (c.id == kFly && flying_) bg = Color{0.18f, 0.56f, 0.36f, 1};
        if ((c.id == kUp && holdUp_) || (c.id == kDown && holdDown_)) bg = Color{0.18f, 0.56f, 0.36f, 1};
        if (c.id == kSpdVal) bg = Color{0.1f, 0.13f, 0.18f, 1};
        if (c.id == kModeBtn) bg = paint_ ? Color{0.9f, 0.5f, 0.15f, 1} : Color{0.2f, 0.26f, 0.34f, 0.95f};
        ui.rect(b.x, b.y, b.w, b.h, bg);
        if (c.id == kSpdVal) { snprintf(buf, sizeof buf, "VEL %.1fX", speed_); label(b, buf, Color{0.8f, 0.95f, 1, 1}); continue; }
        label(b, c.id == kModeBtn ? (paint_ ? "MODO: PINTAR" : "MODO: MOVER") : c.label, white);
    }
    // valores dos ajustes (celula do meio das linhas 4, 5 e 6)
    struct V { int row; const char* name; float v; const char* fmt; } vals[3] = {{4, "RAIO", radius_, "%s %.0f M"}, {5, "FORCA", strength_, "%s %.1f"}, {6, "ALTURA", height_, "%s %.1f M"}};
    for (const V& v : vals) {
        Box b = cellBox(v.row, 1, 1);
        ui.rect(b.x, b.y, b.w, b.h, Color{0.1f, 0.13f, 0.18f, 1});
        snprintf(buf, sizeof buf, v.fmt, v.name, v.v);
        label(b, buf, Color{0.8f, 0.95f, 1, 1});
    }
    // linha de status (mensagem ou ponto tocado)
    Box s = cellBox(kRows - 1, 2, 1);
    ui.rect(s.x, s.y, s.w, s.h, Color{0.1f, 0.13f, 0.18f, 1});
    snprintf(buf, sizeof buf, "ALT %d", mapedit::count());
    label(s, buf, Color{0.8f, 0.95f, 1, 1});
    const float u2 = unit * 0.8f, ty = p.y + 6.0f * dp_ + kRows * 27.0f * dp_ + 2.0f * dp_, lh = 9.0f * u2;
    if (msgT_ > 0.0f) {
        for (int i = 0; i < 3 && size_t(i) * 32 < msg_.size(); ++i)
            ui.text(p.x + 6.0f * dp_, ty + float(i) * lh, u2, msg_.substr(size_t(i) * 32, 32), Color{1, 0.9f, 0.4f, 1});
    } else if (stroking_) {
        snprintf(buf, sizeof buf, "X %.0f Z %.0f Y %.1f", hitX_, hitZ_, hitY_);
        ui.text(p.x + 6.0f * dp_, ty, u2, buf, Color{0.8f, 0.95f, 1, 1});
    }
}

}  // namespace br
