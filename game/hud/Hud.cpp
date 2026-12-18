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

void Hud::drawSettingsPanel(UiRenderer& ui, const TouchControls& tc) {
    const float d = tc.dp(), W = float(tc.width()), H = float(tc.height());
    if (tc.settingsOpen()) {
        ui.rrect(0, 0, W, H, 0, Color{0, 0, 0, 0.55f});
        float px, py, pw, ph;
        tc.panelRect(px, py, pw, ph);
        ui.rrect(px, py, pw, ph, 14 * d, Color{0.07f, 0.09f, 0.14f, 0.96f});
        ui.rrect(px, py, pw, ph, 14 * d, Color{1, 1, 1, 0.25f}, 1.5f * d);
        ui.text(px + 18 * d, py + 12 * d, 20 * d, "AJUSTES · SENSIBILIDADE", kWhite, 0);
        ui.text(px + pw - 18 * d, py + 17 * d, 12 * d, "0 a 200 · 100 = padrão", Color{1, 1, 1, 0.65f}, 2);
        for (const TouchControls::SettingsRow& r : tc.settingsRows()) {
            int v = tc.rowValue(r.index);
            float t = float(v) / float(r.maxv);
            ui.text(r.lx, r.ly, 14 * d, r.label, kWhite, 0);
            ui.text(r.vx, r.ly - 1 * d, 17 * d, num(v), Color{1, 0.88f, 0.3f, 1}, 2);
            float tw = r.tx1 - r.tx0;
            ui.rrect(r.tx0, r.ty - 3.5f * d, tw, 7 * d, 3.5f * d, Color{1, 1, 1, 0.18f});
            if (v > 0) ui.rrect(r.tx0, r.ty - 3.5f * d, tw * t, 7 * d, 3.5f * d, Color{0.95f, 0.45f, 0.2f, 1});
            if (r.maxv == 200) ui.rrect(r.tx0 + tw * 0.5f - 1 * d, r.ty - 7 * d, 2 * d, 14 * d, 1 * d, Color{1, 1, 1, 0.35f});   // marca do 100
            ui.disc(r.tx0 + tw * t, r.ty, 9 * d, Color{1, 1, 1, 1});
            ui.disc(r.tx0 + tw * t, r.ty, 9 * d, Color{0.95f, 0.45f, 0.2f, 1}, 0.25f);
            for (int sgn = -1; sgn <= 1; sgn += 2) {
                float bx = sgn < 0 ? r.minusX : r.plusX;
                ui.disc(bx, r.ty, r.bs * 0.5f, Color{1, 1, 1, 0.20f});
                ui.rrect(bx - r.bs * 0.22f, r.ty - 1.2f * d, r.bs * 0.44f, 2.4f * d, 1.2f * d, kWhite);
                if (sgn > 0) ui.rrect(bx - 1.2f * d, r.ty - r.bs * 0.22f, 2.4f * d, r.bs * 0.44f, 1.2f * d, kWhite);
            }
        }
        for (const TouchControls::EditRect& r : tc.panelButtons()) {
            ui.rrect(r.x, r.y, r.w, r.h, 8 * d, r.action == 1 ? Color{0.2f, 0.7f, 0.3f, 0.95f} : (r.action == 2 ? Color{0.7f, 0.2f, 0.2f, 0.95f} : Color{0.2f, 0.25f, 0.35f, 0.95f}));
            ui.text(r.x + r.w * 0.5f, r.y + r.h * 0.5f - 8 * d, 15 * d, r.label, kWhite, 1, false);
        }
        ui.text(px + 18 * d, py + ph - 34 * d, 12 * d, "Toque na barra ou use - / + (passos de 5). A mira assistida é automática.", Color{1, 1, 1, 0.6f}, 0);
    }
}

void Hud::drawPin(UiRenderer& ui, float x, float y, float size, float a) {
    const float r = size * 0.5f;
    ui.disc(x, y - size * 1.05f, r + size * 0.10f, Color{1, 1, 1, 0.95f * a});
    ui.rrect(x - r * 0.32f, y - size * 0.65f, r * 0.64f, size * 0.62f, r * 0.2f, Color{1, 1, 1, 0.95f * a});
    ui.disc(x, y - size * 1.05f, r, Color{0.92f, 0.16f, 0.18f, a});
    ui.rrect(x - r * 0.22f, y - size * 0.62f, r * 0.44f, size * 0.58f, r * 0.15f, Color{0.92f, 0.16f, 0.18f, a});
    ui.disc(x, y - size * 1.05f, r * 0.38f, Color{1, 1, 1, a});
}

MapLayout Hud::mapLayout(float W, float H, float d) {
    MapLayout L;
    L.s = std::fmin(H * 0.84f, W * 0.62f);
    L.x = (W - L.s) * 0.5f; L.y = (H - L.s) * 0.5f + 8.0f * d;
    L.closeR = 20.0f * d; L.closeX = W - 14.0f * d - L.closeR; L.closeY = 14.0f * d + L.closeR;
    L.remW = std::fmin(150.0f * d, (W - L.x - L.s) - 24.0f * d); L.remH = 40.0f * d;
    L.remX = L.x + L.s + 12.0f * d; L.remY = L.y + L.s - L.remH;
    return L;
}

void Hud::drawMap(UiRenderer& ui, float W, float H, float d, const Match& m, const Vec3& pp, float yaw, float time) {
    const MapLayout L = mapLayout(W, H, d);
    const float K = World::kSize;
    auto toX = [&](float wx) { return L.x + (wx / K + 0.5f) * L.s; };
    auto toY = [&](float wz) { return L.y + (wz / K + 0.5f) * L.s; };
    ui.rrect(0, 0, W, H, 0, Color{0.02f, 0.04f, 0.10f, 0.78f});
    ui.rrect(L.x - 6 * d, L.y - 6 * d, L.s + 12 * d, L.s + 12 * d, 14 * d, Color{0, 0, 0, 0.55f});
    ui.image(5, L.x, L.y, L.s, L.s, 0, 0, 1, 1, Color{1, 1, 1, 1}, 10 * d);
    // grade 8x8 (A-H / 1-8)
    const int G = 8;
    for (int i = 1; i < G; ++i) {
        float t = float(i) / float(G) * L.s;
        ui.rrect(L.x + t - 0.5f * d, L.y, 1.0f * d, L.s, 0, Color{1, 1, 1, 0.16f});
        ui.rrect(L.x, L.y + t - 0.5f * d, L.s, 1.0f * d, 0, Color{1, 1, 1, 0.16f});
    }
    for (int i = 0; i < G; ++i) {
        char c[2] = {char('A' + i), 0}, n[2] = {char('1' + i), 0};
        float t = (float(i) + 0.5f) / float(G) * L.s;
        ui.text(L.x + t, L.y + 3 * d, 11 * d, c, Color{1, 1, 1, 0.85f}, 1);
        ui.text(L.x + 5 * d, L.y + t - 6 * d, 11 * d, n, Color{1, 1, 1, 0.85f}, 0);
    }
    ui.rrect(L.x, L.y, L.s, L.s, 10 * d, Color{1, 1, 1, 0.75f}, 2 * d);
    // rota do aviao (enquanto ainda ha tempo de pular)
    if (m.phase == Phase::Plane || m.phase == Phase::Freefall || m.phase == Phase::Parachute) {
        const Vec3 a = m.planeRouteStart(), b = m.planeRouteEnd();
        float ax = toX(a.x), ay = toY(a.z), bx = toX(b.x), by = toY(b.z), len = std::hypot(bx - ax, by - ay);
        int n = int(len / (9.0f * d));
        for (int i = 0; i <= n; ++i) { float t = float(i) / float(std::max(n, 1)); ui.disc(ax + (bx - ax) * t, ay + (by - ay) * t, 1.8f * d, Color{1, 0.85f, 0.25f, 0.85f}); }
        ui.disc(toX(m.planePos.x), toY(m.planePos.z), 5.5f * d, Color{1, 0.8f, 0.1f, 1});
        ui.disc(toX(m.planePos.x), toY(m.planePos.z), 5.5f * d, Color{0.3f, 0.2f, 0.0f, 1}, 0.30f);
    }
    // zona segura: circulo atual (azul) e proximo (branco)
    if (m.zone.active) {
        float zx = toX(m.zone.cx), zy = toY(m.zone.cz), zr = m.zone.r / K * L.s;
        ui.disc(zx, zy, zr, Color{0.35f, 0.65f, 1.0f, 0.95f}, 0.012f);
        float tx = toX(m.zone.tx), ty = toY(m.zone.tz), tr = m.zone.tr / K * L.s;
        ui.disc(tx, ty, tr, Color{1, 1, 1, 0.95f}, 0.012f);
    }
    // marcacao + linha tracejada ate ela
    float px = toX(pp.x), py = toY(pp.z);
    if (m.hasMarker) {
        float mx = toX(m.markerX), my = toY(m.markerZ), len = std::hypot(mx - px, my - py);
        int n = int(len / (8.0f * d));
        for (int i = 1; i < n; ++i) { float t = float(i) / float(n); if (i % 2) ui.disc(px + (mx - px) * t, py + (my - py) * t, 1.6f * d, Color{1, 1, 1, 0.85f}); }
        drawPin(ui, mx, my, 15.0f * d);
        char b[32]; std::snprintf(b, sizeof b, "%d m", int(m.markerDistance(pp) + 0.5f));
        float tw = ui.textWidth(b, 12 * d) + 14 * d;
        ui.rrect(mx - tw * 0.5f, my + 4 * d, tw, 18 * d, 9 * d, Color{0, 0, 0, 0.65f});
        ui.text(mx, my + 7 * d, 12 * d, b, kWhite, 1, false);
    }
    // jogador
    float pulse = 0.5f + 0.5f * std::sin(time * 4.0f);
    ui.disc(px, py, (9.0f + 3.0f * pulse) * d, Color{1, 1, 1, 0.20f});
    ui.disc(px, py, 6.0f * d, Color{1, 1, 1, 1});
    ui.disc(px, py, 6.0f * d, Color{0.9f, 0.2f, 0.15f, 1}, 0.42f);
    ui.disc(px + std::sin(yaw) * 11.0f * d, py + std::cos(yaw) * 11.0f * d, 3.2f * d, Color{1, 0.9f, 0.2f, 1});
    // cabecalho, dica e botoes
    ui.text(L.x, L.y - 24 * d, 17 * d, "MAPA", kWhite, 0);
    ui.text(L.x + L.s, L.y - 21 * d, 12 * d, "Toque no mapa para marcar um local", Color{1, 1, 1, 0.8f}, 2);
    ui.disc(L.closeX, L.closeY, L.closeR, Color{0.85f, 0.2f, 0.22f, 1});
    ui.text(L.closeX, L.closeY - 11 * d, 22 * d, "X", kWhite, 1, false);
    if (m.hasMarker) {
        ui.rrect(L.remX, L.remY, L.remW, L.remH, 10 * d, Color{0.12f, 0.14f, 0.26f, 0.95f});
        ui.rrect(L.remX, L.remY, L.remW, L.remH, 10 * d, Color{1, 1, 1, 0.5f}, 1.5f * d);
        ui.text(L.remX + L.remW * 0.5f, L.remY + L.remH * 0.5f - 7 * d, 13 * d, "Remover marcação", kWhite, 1, false);
    }
    // legenda
    ui.disc(L.x + L.s + 18 * d, L.y + 14 * d, 4 * d, Color{0.9f, 0.2f, 0.15f, 1});
    ui.text(L.x + L.s + 28 * d, L.y + 7 * d, 12 * d, "Você", kWhite, 0);
    ui.rrect(L.x + L.s + 14 * d, L.y + 30 * d, 8 * d, 8 * d, 2 * d, Color{0.84f, 0.28f, 0.22f, 1});
    ui.text(L.x + L.s + 28 * d, L.y + 27 * d, 12 * d, "Casas", kWhite, 0);
    if (m.zone.active) {
        ui.disc(L.x + L.s + 18 * d, L.y + 50 * d, 5 * d, Color{0.35f, 0.65f, 1.0f, 1}, 0.25f);
        ui.text(L.x + L.s + 28 * d, L.y + 43 * d, 12 * d, "Zona segura", kWhite, 0);
    }
}

void Hud::updateVisibility(TouchControls& tc, const Match& m) {
    bool play = m.phase == Phase::Playing;
    bool armed = m.currentWeapon() != kNoWeapon;
    tc.setVisible(kBtnFire, play && armed);
    tc.setVisible(kBtnFire2, play && armed);
    tc.setVisible(kBtnJump, (m.phase != Phase::Dead || m.deadTime() > m.respawnDelay) && m.phase != Phase::Parachute);
    tc.setVisible(kBtnCrouch, play);
    tc.setVisible(kBtnProne, play);
    tc.setVisible(kBtnReload, play && armed);
    tc.setVisible(kBtnScope, play && armed);
    tc.setVisible(kBtnPickup, play && m.nearLoot >= 0);
    tc.setVisible(kBtnHeal, play && m.medkits > 0);
    tc.setVisible(kBtnSlot1, play);
    tc.setVisible(kBtnSlot2, play);
    tc.setVisible(kBtnEdit, true);
    tc.setVisible(kBtnPeek, play);
    tc.setVisible(kBtnScopeSel, play && armed);
    tc.setVisible(kBtnSprint, play);
    tc.setVisible(kBtnSettings, true);
    tc.setVisible(kBtnLobby, m.phase == Phase::Dead && m.deadTime() > m.respawnDelay);
}

void Hud::draw(UiRenderer& ui, const TouchControls& tc, const Match& m, const Player& pl, const Vec3& pp, float camHeading, float fps, float altitude, const HudExtras* hx) {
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
        if (hx && hx->hasMarker) {   // alfinete da marcacao na bussola (preso na borda quando esta fora de vista)
            float a = wrapAngle(hx->markerBearing - camHeading);
            float lim = 0.95f, aa = clampf(a, -lim, lim);
            float x = cx + aa / lim * (cw * 0.5f - 14 * d);
            drawPin(ui, x, cy0 + 17 * d, 9.0f * d, std::fabs(a) > lim ? 0.55f : 1.0f);
        }
    }

    // ---- zona segura: aviso central
    if (m.zone.active && play) {
        char zb[96];
        if (m.zone.playerOutside) std::snprintf(zb, sizeof zb, "FORA DA ZONA! -%d/s", int(m.zone.dps + 0.5f));
        else if (m.zone.state == 1) std::snprintf(zb, sizeof zb, "Zona encolhendo... %ds", int(m.zone.timer + 0.5f));
        else if (m.zone.state == 0) std::snprintf(zb, sizeof zb, "Zona encolhe em %ds", int(m.zone.timer + 0.5f));
        else std::snprintf(zb, sizeof zb, "Zona final!");
        float zw = ui.textWidth(zb, 14 * d) + 28 * d;
        Color zc = m.zone.playerOutside ? Color{0.75f, 0.12f, 0.10f, 0.92f} : Color{0.10f, 0.25f, 0.55f, 0.85f};
        ui.rrect(W * 0.5f - zw * 0.5f, 58 * d, zw, 26 * d, 13 * d, zc);
        ui.text(W * 0.5f, 63 * d, 14 * d, zb, kWhite, 1, false);
        if (m.zone.playerOutside) ui.rrect(-14 * d, -14 * d, W + 28 * d, H + 28 * d, 50 * d, Color{0.25f, 0.5f, 1.0f, 0.35f}, 30.0f * d);
    }
    // ---- fim de partida (vitoria / colocacao)
    if (m.matchOver) {
        ui.rrect(0, 0, W, H, 0, Color{0, 0, 0, 0.35f});
        const char* big = m.placement == 1 ? "VITÓRIA!" : "FIM DE PARTIDA";
        ui.text(W * 0.5f, H * 0.30f, 54 * d, big, m.placement == 1 ? Color{1, 0.85f, 0.25f, 1} : kWhite, 1);
        char pb[64];
        std::snprintf(pb, sizeof pb, "Colocação #%d  ·  %d abates", m.placement, m.kills);
        ui.text(W * 0.5f, H * 0.30f + 66 * d, 22 * d, pb, kWhite, 1);
        ui.text(W * 0.5f, H * 0.30f + 100 * d, 15 * d, "Toque no botão de sair para voltar ao lobby", Color{1, 1, 1, 0.85f}, 1);
    }

    // ---- topo direito: FPS e avisos
    {
        char b[32]; std::snprintf(b, sizeof b, "%d FPS", int(fps + 0.5f));
        ui.text(W - 50 * d, 10 * d, 12 * d, b, Color{1, 1, 1, 0.8f}, 2);
        if (hx && hx->pingMs >= 0) { char pb[24]; std::snprintf(pb, sizeof pb, "%d ms", hx->pingMs); ui.text(W - 50 * d, 24 * d, 12 * d, pb, hx->pingMs < 80 ? Color{0.5f, 1, 0.5f, 0.9f} : (hx->pingMs < 160 ? Color{1, 0.85f, 0.3f, 0.9f} : Color{1, 0.4f, 0.35f, 0.9f}), 2); }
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
    const int scope = hx ? hx->scope : 0;
    const float sb = hx ? hx->scopeBlend : 0.0f;
    if (play && m.currentWeapon() != kNoWeapon) {
        if (scope == kScopeRedDot) {   // ponto vermelho
            ui.disc(W * 0.5f, H * 0.5f, 11 * d, Color{1, 0.2f, 0.15f, 0.35f}, 0.12f);
            ui.disc(W * 0.5f, H * 0.5f, (m.crosshairRed ? 4.6f : 3.2f) * d, Color{1, 0.12f, 0.1f, 1});
        } else if (scope >= kScope2x && sb > 0.02f) {
            // luneta: tudo escuro fora do circulo + retícula fina
            const float cx = W * 0.5f, cy = H * 0.5f, R = H * (scope == kScope2x ? 0.44f : 0.41f), Ro = std::hypot(W, H) * 0.52f;
            ui.disc(cx, cy, Ro, Color{0, 0, 0, 0.97f * sb}, 1.0f - R / Ro);
            ui.disc(cx, cy, R, Color{0, 0, 0, 0.9f * sb}, 2.0f * d / R);
            const Color lc = m.crosshairRed ? Color{0.95f, 0.1f, 0.08f, 0.95f * sb} : Color{0.05f, 0.05f, 0.05f, 0.95f * sb};
            float t = std::max(1.0f, 0.9f * d), gap = R * 0.05f;
            ui.rrect(cx - R, cy - t * 0.5f, R - gap, t, t * 0.5f, lc);
            ui.rrect(cx + gap, cy - t * 0.5f, R - gap, t, t * 0.5f, lc);
            ui.rrect(cx - t * 0.5f, cy + gap, t, R - gap, t * 0.5f, lc);
            if (scope == kScope2x) ui.rrect(cx - t * 0.5f, cy - R, t, R - gap, t * 0.5f, lc);
            float tk = scope == kScopeAwm ? 2.2f * d : 1.4f * d;
            for (int i = 1; i <= 4; ++i) {   // marcas de distancia (mil-dots)
                float o = R * 0.11f * float(i);
                ui.rrect(cx - tk * 3.0f, cy + o - tk * 0.5f, tk * 6.0f, tk, tk * 0.5f, lc);
                ui.rrect(cx + o - tk * 0.5f, cy - tk * 3.0f, tk, tk * 6.0f, tk * 0.5f, lc);
                ui.rrect(cx - o - tk * 0.5f, cy - tk * 3.0f, tk, tk * 6.0f, tk * 0.5f, lc);
            }
            ui.disc(cx, cy, 1.6f * d, Color{1, 0.1f, 0.1f, sb});
            ui.text(cx, cy - R * 0.80f, 13 * d, scope == kScopeAwm ? "AWM 8x" : (scope == kScope4x ? "4x" : "2x"), Color{1, 1, 1, 0.75f * sb}, 1);
        } else crosshair(ui, W * 0.5f, H * 0.5f, 13 * d, m.crosshairRed ? Color{1, 0.12f, 0.1f, 1} : Color{1, 1, 1, m.scoped ? 0.95f : 0.7f});   // vermelha = inimigo perto da mira
    }
    // marcador de acerto (X): branco no corpo, vermelho na cabeca, grande ao eliminar
    if (play && m.hitMarker > 0.01f) {
        const float cx = W * 0.5f, cy = H * 0.5f, a = std::fmin(1.0f, m.hitMarker * 2.0f);
        Color c = m.hitMarkerHead > 0.01f || m.hitKill ? Color{1, 0.15f, 0.1f, a} : Color{1, 1, 1, a};
        float g = (m.hitKill ? 15.0f : 10.0f) * d + (1.0f - m.hitMarker) * 4.0f * d;
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sy = -1; sy <= 1; sy += 2)
                for (int k = 0; k < 3; ++k) ui.disc(cx + sx * (g + k * 3.2f * d), cy + sy * (g + k * 3.2f * d), (m.hitKill ? 1.9f : 1.5f) * d, c);
    }
    // de onde vieram os tiros em voce
    if (play && m.hurtT > 0.01f) {
        float rel = wrapAngle(m.hurtHeading - camHeading), a = std::fmin(1.0f, m.hurtT * 1.5f), R = 92.0f * d;
        for (int k = 0; k < 5; ++k) {
            float aa = rel + (float(k) - 2.0f) * 0.09f;
            ui.disc(W * 0.5f + std::sin(aa) * R, H * 0.5f - std::cos(aa) * R, (3.4f - std::fabs(float(k) - 2.0f) * 0.5f) * d, Color{1, 0.12f, 0.1f, a});
        }
    }
    if (hx && hx->hasMarker && hx->markerOnScreen && scope < kScope2x) {   // alfinete da marcacao no mundo + distancia
        float x = clampf(hx->markerSX, 24 * d, W - 24 * d), y = clampf(hx->markerSY, 70 * d, H - 60 * d);
        drawPin(ui, x, y, 18.0f * d);
        char b[24]; std::snprintf(b, sizeof b, "%d m", int(hx->markerDist + 0.5f));
        ui.text(x, y + 3 * d, 12 * d, b, kWhite, 1);
    }
    if (hx && play) {
        // nome e vida dos bots
        const float scR = H * (scope == kScope2x ? 0.44f : 0.41f);
        auto outside = [&](float x, float y) { return scope >= kScope2x && sb > 0.5f && std::hypot(x - W * 0.5f, y - H * 0.5f) > scR * 0.97f; };
        for (const HudBotLabel& l : hx->labels) {
            if (outside(l.x, l.y)) continue;
            float s = l.scale, w = 46 * d * s, hgt = 5 * d * s;
            ui.text(l.x, l.y - 17 * d * s, 11 * d * s, l.name.empty() ? "Bot " + num(l.id + 1) : l.name, Color{1, 1, 1, 0.92f}, 1);
            ui.rrect(l.x - w * 0.5f, l.y - 4 * d * s, w, hgt, hgt * 0.5f, Color{0, 0, 0, 0.55f});
            if (l.health01 > 0.01f) ui.rrect(l.x - w * 0.5f, l.y - 4 * d * s, w * l.health01, hgt, hgt * 0.5f, Color{0.95f, 0.25f + 0.5f * l.health01, 0.2f, 1});
        }
        // numeros de dano
        for (const HudPop& p : hx->pops) {
            if (outside(p.x, p.y)) continue;
            Color c = p.head ? Color{1, 0.12f, 0.1f, p.alpha} : Color{1, 0.86f, 0.1f, p.alpha};
            ui.text(p.x, p.y - 12 * d * p.scale, (p.head ? 24.0f : 19.0f) * d * p.scale, num(p.dmg), c, 1);
        }
    }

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
                if (m.phase == Phase::Dead) ui.text(x, y - 5 * d, 10 * d, "RENASCER", kWhite, 1, false);
                else if (m.phase == Phase::Plane || m.phase == Phase::Freefall) ui.text(x, y - 7 * d, 12 * d, m.phase == Phase::Plane ? "PULAR" : "ABRIR", kWhite, 1, false);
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
            case kBtnPeek: {   // olhadinha: icone de olho
                roundButton(ui, x, y, r, Color{1, 1, 1, (held ? 0.45f : 0.22f) * dim}, held, sel);
                ui.rrect(x - r * 0.62f, y - r * 0.30f, r * 1.24f, r * 0.60f, r * 0.30f, Color{1, 1, 1, 0.95f}, r * 0.10f);
                ui.disc(x, y, r * 0.21f, Color{1, 1, 1, 0.95f});
                break;
            }
            case kBtnScopeSel: {
                roundButton(ui, x, y, r, Color{0.2f, 0.45f, 0.9f, 0.55f * dim}, held, sel);
                const char* nm = m.sniper() ? "8x" : (m.scopeSel == 0 ? "PV" : (m.scopeSel == 1 ? "2x" : "4x"));
                ui.text(x, y - r * 0.38f, r * 0.8f, nm, kWhite, 1, false);
                break;
            }
            case kBtnSprint: {   // CORRER: acende em verde enquanto corre
                roundButton(ui, x, y, r, m.sprinting ? Color{0.2f, 0.8f, 0.35f, 0.75f * dim} : Color{1, 1, 1, 0.22f * dim}, held, sel);
                ui.chevron(x, y, r * 0.9f, Color{1, 1, 1, 0.95f}, true);   // setas duplas para cima
                break;
            }
            case kBtnSettings: {
                roundButton(ui, x, y, r, Color{0, 0, 0, 0.45f}, held, sel);
                ui.text(x, y - r * 0.40f, r * 0.62f, "SENS", kWhite, 1, false);
                break;
            }
            case kBtnLobby: {
                roundButton(ui, x, y, r, Color{0.2f, 0.45f, 0.9f, 0.7f * dim}, held, sel);
                ui.text(x, y - r * 0.28f, r * 0.50f, "LOBBY", kWhite, 1, false);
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
        if (m.deadTime() > m.respawnDelay) ui.text(W * 0.5f, H * 0.38f + 44 * d, 15 * d, "RENASCER volta à partida · LOBBY sai para o menu", Color{1, 1, 1, 0.9f}, 1);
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
            static const char* nm[kBtnCount] = {"Tiro", "Tiro 2", "Pulo", "Agachar", "Deitar", "Recarregar", "Mira", "Pegar", "Curar", "Arma 1", "Arma 2", "HUD", "Olhadinha", "Trocar mira", "Ajustes", "Lobby", "Correr"};
            char b[64]; std::snprintf(b, sizeof b, "Selecionado: %s (raio %d dp)", nm[tc.selected()], int(tc.config(tc.selected()).sizeDp + 0.5f));
            ui.text(W * 0.5f, 120 * d, 13 * d, b, Color{1, 0.9f, 0.4f, 1}, 1);
        }
    }
    drawSettingsPanel(ui, tc);
    (void)pl; (void)pp;
}

}  // namespace br
