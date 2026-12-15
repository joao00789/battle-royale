#include "hud/Hud.h"
#include <cmath>
#include <cstdio>
#include <string>

namespace br {

namespace {
const Color kWhite{1, 1, 1, 1};
Color A(const Color& c, float a) { return Color{c.r, c.g, c.b, c.a * a}; }
std::string num(int v) { char b[32]; std::snprintf(b, sizeof b, "%d", v); return b; }

void roundButton(UiRenderer& ui, float x, float y, float r, const Color& fill, bool pressed, bool selected) {
    ui.disc(x, y, r, A(fill, pressed ? 1.35f : 1.0f));
    ui.disc(x, y, r, Color{1, 1, 1, selected ? 0.95f : 0.55f}, selected ? 0.10f : 0.06f);
}
void crosshair(UiRenderer& ui, float x, float y, float r, const Color& c) {
    ui.disc(x, y, r * 0.62f, c, 0.09f);
    ui.disc(x, y, r * 0.09f, c);
    float t = r * 0.07f, l = r * 0.30f, g = r * 0.70f;
    ui.rrect(x - t, y - g - l * 0.5f, 2 * t, l, t, c);
    ui.rrect(x - t, y + g - l * 0.5f, 2 * t, l, t, c);
    ui.rrect(x - g - l * 0.5f, y - t, l, 2 * t, t, c);
    ui.rrect(x + g - l * 0.5f, y - t, l, 2 * t, t, c);
}
}  // namespace

void Hud::updateVisibility(TouchControls& tc, const Match& m) {
    bool play = m.phase == Phase::Playing;
    bool armed = m.currentWeapon() != kNoWeapon;
    tc.setVisible(kBtnFire, play && armed);
    tc.setVisible(kBtnFire2, play && armed);
    tc.setVisible(kBtnJump, m.phase != Phase::Dead && m.phase != Phase::Parachute);
    tc.setVisible(kBtnCrouch, play);
    tc.setVisible(kBtnProne, play);
    tc.setVisible(kBtnReload, play && armed);
    tc.setVisible(kBtnScope, play && armed);
    tc.setVisible(kBtnPickup, play && m.nearLoot >= 0);
    tc.setVisible(kBtnHeal, play && m.medkits > 0);
    tc.setVisible(kBtnSlot1, play);
    tc.setVisible(kBtnSlot2, play);
    tc.setVisible(kBtnEdit, true);
}

void Hud::draw(UiRenderer& ui, const TouchControls& tc, const Match& m, const Player& pl, const Vec3& pp, float camHeading, float fps, float altitude) {
    const float d = tc.dp(), W = float(tc.width()), H = float(tc.height());
    const bool edit = tc.editing();
    const bool play = m.phase == Phase::Playing;

    // dano: vinheta vermelha
    if (m.damageFlash > 0.01f) ui.rrect(-20 * d, -20 * d, W + 40 * d, H + 40 * d, 60 * d, Color{0.9f, 0.05f, 0.05f, 0.55f * m.damageFlash}, 46.0f * d);

    // ---- topo central: vivos / abates + bussola
    {
        float cx = W * 0.5f, y = 8.0f * d;
        ui.rrect(cx - 78 * d, y, 74 * d, 22 * d, 11 * d, Color{0, 0, 0, 0.42f});
        ui.rrect(cx + 4 * d, y, 74 * d, 22 * d, 11 * d, Color{0, 0, 0, 0.42f});
        ui.text(cx - 41 * d, y + 3.5f * d, 14 * d, "VIVOS " + num(m.alive), kWhite, 1);
        ui.text(cx + 41 * d, y + 3.5f * d, 14 * d, "ABATES " + num(m.kills), Color{1, 0.85f, 0.3f, 1}, 1);
        // bussola
        const float cw = 210 * d, cy0 = y + 28 * d;
        ui.rrect(cx - cw * 0.5f, cy0, cw, 18 * d, 9 * d, Color{0, 0, 0, 0.30f});
        static const char* names[8] = {"N", "NE", "L", "SE", "S", "SO", "O", "NO"};
        for (int i = 0; i < 8; ++i) {
            float a = wrapAngle(float(i) * 0.7853982f - camHeading);
            if (std::fabs(a) > 0.95f) continue;
            float x = cx + a / 0.95f * (cw * 0.5f - 14 * d);
            float al = 1.0f - std::fabs(a) / 0.95f * 0.7f;
            ui.text(x, cy0 + 2.5f * d, (i % 2 == 0 ? 13.0f : 10.0f) * d, names[i], Color{1, i == 0 ? 0.5f : 1.0f, i == 0 ? 0.4f : 1.0f, al}, 1, false);
        }
        ui.rrect(cx - 1 * d, cy0 + 15 * d, 2 * d, 7 * d, 1 * d, Color{1, 0.9f, 0.2f, 1});
    }

    // ---- topo direito: FPS e avisos
    {
        char b[32]; std::snprintf(b, sizeof b, "%d FPS", int(fps + 0.5f));
        ui.text(W - 50 * d, 10 * d, 12 * d, b, Color{1, 1, 1, 0.8f}, 2);
        float y = 56 * d;
        for (const FeedLine& f : m.feed) {
            float a = std::fmin(1.0f, f.life * 1.5f);
            float w = ui.textWidth(f.text, 13 * d) + 16 * d;
            ui.rrect(W - w - 10 * d, y, w, 22 * d, 8 * d, Color{0, 0, 0, 0.45f * a});
            ui.text(W - 18 * d, y + 4 * d, 13 * d, f.text, Color{1, 1, 1, a}, 2, false);
            y += 25 * d;
        }
    }

    // ---- mira
    if (play && m.currentWeapon() != kNoWeapon) crosshair(ui, W * 0.5f, H * 0.5f, 13 * d, Color{1, 1, 1, m.scoped ? 0.95f : 0.7f});

    // ---- vida e colete (centro inferior)
    if (play || m.phase == Phase::Dead) {
        float bw = 170 * d, bx = W * 0.5f - bw * 0.5f, by = H - 92 * d;
        ui.rrect(bx, by, bw, 9 * d, 4.5f * d, Color{0, 0, 0, 0.5f});
        float hp = m.health / 100.0f;
        Color hc = hp > 0.5f ? Color{0.35f, 0.85f, 0.35f, 1} : (hp > 0.25f ? Color{0.95f, 0.75f, 0.2f, 1} : Color{0.9f, 0.25f, 0.2f, 1});
        if (hp > 0.01f) ui.rrect(bx, by, bw * hp, 9 * d, 4.5f * d, hc);
        ui.rrect(bx, by - 9 * d, bw, 6 * d, 3 * d, Color{0, 0, 0, 0.5f});
        if (m.armor > 0.5f) ui.rrect(bx, by - 9 * d, bw * (m.armor / 100.0f), 6 * d, 3 * d, Color{0.35f, 0.65f, 1.0f, 1});
        ui.text(bx + bw * 0.5f, by - 0.5f * d, 9 * d, num(int(m.health + 0.5f)), kWhite, 1);
    }

    // ---- fases do voo
    if (m.phase == Phase::Plane || m.phase == Phase::Freefall || m.phase == Phase::Parachute) {
        float cx = W * 0.5f;
        std::string t1 = m.phase == Phase::Plane ? "NO AVIÃO" : (m.phase == Phase::Freefall ? "QUEDA LIVRE" : "PARAQUEDAS");
        ui.text(cx, H * 0.70f, 24 * d, t1, Color{1, 1, 1, 0.95f}, 1);
        std::string t2 = m.phase == Phase::Plane ? "Toque em PULAR quando chegar na área que quiser" : (m.phase == Phase::Freefall ? "Incline com o analógico · PULAR abre o paraquedas" : "Use o analógico para escolher onde pousar");
        ui.text(cx, H * 0.70f + 30 * d, 13 * d, t2, Color{1, 1, 1, 0.85f}, 1);
        if (m.phase == Phase::Plane) {
            float bw = 220 * d, bx = cx - bw * 0.5f, by = H * 0.70f + 52 * d;
            ui.rrect(bx, by, bw, 6 * d, 3 * d, Color{0, 0, 0, 0.45f});
            ui.rrect(bx, by, bw * m.planeProgress(), 6 * d, 3 * d, Color{1, 0.7f, 0.2f, 1});
        }
        ui.rrect(W - 120 * d, H - 56 * d, 104 * d, 38 * d, 10 * d, Color{0, 0, 0, 0.42f});
        ui.text(W - 68 * d, H - 52 * d, 11 * d, "ALTITUDE", Color{1, 1, 1, 0.7f}, 1, false);
        ui.text(W - 68 * d, H - 39 * d, 17 * d, num(int(altitude)) + " m", kWhite, 1);
    }

    // ---- analogico
    {
        float x = tc.joyBaseX(), y = tc.joyBaseY(), r = tc.joyRadius();
        bool act = tc.joyActive();
        ui.disc(x, y, r, Color{1, 1, 1, act ? 0.16f : 0.10f});
        ui.disc(x, y, r, Color{1, 1, 1, 0.38f}, 0.05f);
        ui.disc(tc.joyKnobX(), tc.joyKnobY(), r * 0.42f, Color{1, 1, 1, act ? 0.55f : 0.30f});
    }

    // ---- botoes
    for (int b = 0; b < kBtnCount; ++b) {
        if (!tc.shown(b)) continue;
        float x = tc.cx(b), y = tc.cy(b), r = tc.radius(b);
        bool sel = edit && tc.selected() == b, held = tc.held(b);
        float dim = edit ? 0.8f : 1.0f;
        switch (b) {
            case kBtnFire: case kBtnFire2: {
                roundButton(ui, x, y, r, Color{0.95f, 0.30f, 0.18f, 0.55f * dim}, held, sel);
                crosshair(ui, x, y, r * 0.78f, Color{1, 1, 1, 0.95f});
                if (b == kBtnFire2) ui.text(x, y + r * 0.58f, 9 * d, "2", kWhite, 1, false);
                break;
            }
            case kBtnJump: {
                roundButton(ui, x, y, r, Color{1, 1, 1, 0.22f * dim}, held, sel);
                if (m.phase == Phase::Plane || m.phase == Phase::Freefall) ui.text(x, y - 7 * d, 12 * d, m.phase == Phase::Plane ? "PULAR" : "ABRIR", kWhite, 1, false);
                else ui.chevron(x, y, r * 0.9f, Color{1, 1, 1, 0.95f}, false);
                break;
            }
            case kBtnCrouch: roundButton(ui, x, y, r, Color{1, 1, 1, (m.crouching ? 0.45f : 0.22f) * dim}, held, sel); ui.chevronDown(x, y, r * 0.9f, Color{1, 1, 1, 0.95f}); break;
            case kBtnProne: {
                roundButton(ui, x, y, r, Color{1, 1, 1, (m.prone ? 0.45f : 0.22f) * dim}, held, sel);
                ui.rrect(x - r * 0.55f, y - r * 0.08f, r * 0.85f, r * 0.26f, r * 0.12f, Color{1, 1, 1, 0.95f});   // corpo deitado
                ui.disc(x + r * 0.50f, y + r * 0.02f, r * 0.17f, Color{1, 1, 1, 0.95f});                          // cabeca
                break;
            }
            case kBtnReload: {
                roundButton(ui, x, y, r, Color{1, 1, 1, 0.22f * dim}, held, sel);
                if (m.reloading()) ui.disc(x, y, r * 0.78f, Color{1, 0.8f, 0.2f, 0.9f}, 0.10f);
                ui.text(x, y - r * 0.42f, r * 0.9f, "R", kWhite, 1, false);
                break;
            }
            case kBtnScope: {
                roundButton(ui, x, y, r, Color{1, 1, 1, (m.scoped ? 0.45f : 0.22f) * dim}, held, sel);
                crosshair(ui, x, y, r * 0.62f, Color{1, 1, 1, 0.95f});
                break;
            }
            case kBtnPickup: {
                roundButton(ui, x, y, r, Color{0.25f, 0.75f, 0.35f, 0.65f * dim}, held, sel);
                ui.text(x, y - r * 0.28f, r * 0.55f, "PEGAR", kWhite, 1, false);
                if (m.nearLoot >= 0 && !edit) ui.text(x, y - r - 18 * d, 13 * d, kItemNames[m.loot[size_t(m.nearLoot)].type], Color{1, 1, 0.6f, 1}, 1);
                break;
            }
            case kBtnHeal: {
                roundButton(ui, x, y, r, Color{1, 1, 1, 0.22f * dim}, held, sel);
                float t = r * 0.16f, l = r * 0.55f;
                ui.rrect(x - t, y - l, 2 * t, 2 * l, t * 0.6f, Color{0.95f, 0.25f, 0.25f, 1});
                ui.rrect(x - l, y - t, 2 * l, 2 * t, t * 0.6f, Color{0.95f, 0.25f, 0.25f, 1});
                ui.disc(x + r * 0.7f, y - r * 0.7f, r * 0.34f, Color{0, 0, 0, 0.7f});
                ui.text(x + r * 0.7f, y - r * 0.7f - r * 0.2f, r * 0.5f, num(m.medkits), kWhite, 1, false);
                break;
            }
            case kBtnSlot1: case kBtnSlot2: {
                int s = b == kBtnSlot1 ? 0 : 1;
                bool cur = m.current == s;
                ui.rrect(x - r * 1.5f, y - r, r * 3.0f, r * 2.0f, 8 * d, Color{0, 0, 0, cur ? 0.55f : 0.35f});
                ui.rrect(x - r * 1.5f, y - r, r * 3.0f, r * 2.0f, 8 * d, Color{1, cur ? 0.8f : 1.0f, cur ? 0.2f : 1.0f, cur ? 1.0f : 0.4f}, cur ? 2.5f * d : 1.5f * d);
                if (m.weapon[s] != kNoWeapon) {
                    ui.text(x, y - r * 0.80f, r * 0.55f, kWeaponDefs[m.weapon[s]].name, kWhite, 1, false);
                    ui.text(x, y + r * 0.02f, r * 0.60f, num(m.mag[s]), cur ? Color{1, 0.9f, 0.4f, 1} : Color{1, 1, 1, 0.8f}, 1, false);
                } else ui.text(x, y - r * 0.35f, r * 0.55f, "-", Color{1, 1, 1, 0.4f}, 1, false);
                break;
            }
            case kBtnEdit: {
                roundButton(ui, x, y, r, Color{0, 0, 0, 0.45f}, held, edit);
                ui.text(x, y - r * 0.5f, r * 0.75f, edit ? "X" : "HUD", kWhite, 1, false);
                break;
            }
        }
    }

    // municao junto do botao de tiro
    if (play && m.currentWeapon() != kNoWeapon && tc.shown(kBtnFire)) {
        float x = tc.cx(kBtnFire), y = tc.cy(kBtnFire) - tc.radius(kBtnFire) - 30 * d;
        ui.text(x - 4 * d, y, 22 * d, num(m.mag[m.current]), kWhite, 2);
        ui.text(x + 2 * d, y + 7 * d, 14 * d, "/ " + num(m.reserve), Color{1, 1, 1, 0.75f}, 0);
        if (m.reloading()) ui.text(x, y - 18 * d, 12 * d, "RECARREGANDO", Color{1, 0.85f, 0.3f, 1}, 1);
    }

    // ---- eliminado
    if (m.phase == Phase::Dead) {
        ui.rrect(0, 0, W, H, 0, Color{0, 0, 0, 0.45f});
        ui.text(W * 0.5f, H * 0.38f, 34 * d, "VOCÊ FOI ELIMINADO", Color{1, 0.35f, 0.3f, 1}, 1);
    }

    // ---- modo de edicao
    if (edit) {
        ui.rrect(0, 0, W, H, 0, Color{0, 0, 0, 0.30f});
        for (const TouchControls::EditRect& r : tc.editRects()) {
            ui.rrect(r.x, r.y, r.w, r.h, 8 * d, r.action == 3 ? Color{0.2f, 0.7f, 0.3f, 0.9f} : Color{0.15f, 0.2f, 0.3f, 0.9f});
            ui.text(r.x + r.w * 0.5f, r.y + r.h * 0.5f - 8 * d, 16 * d, r.label, kWhite, 1, false);
        }
        ui.text(W * 0.5f, 102 * d, 13 * d, "Arraste os botões (inclusive o de tiro) · toque num botão e use - / + para o tamanho", Color{1, 1, 1, 0.95f}, 1);
        if (tc.selected() >= 0) {
            static const char* nm[kBtnCount] = {"Tiro", "Tiro 2", "Pulo", "Agachar", "Deitar", "Recarregar", "Mira", "Pegar", "Curar", "Arma 1", "Arma 2", "HUD"};
            char b[64]; std::snprintf(b, sizeof b, "Selecionado: %s (raio %d dp)", nm[tc.selected()], int(tc.config(tc.selected()).sizeDp + 0.5f));
            ui.text(W * 0.5f, 120 * d, 13 * d, b, Color{1, 0.9f, 0.4f, 1}, 1);
        }
    }
    (void)pl; (void)pp;
}

}  // namespace br
