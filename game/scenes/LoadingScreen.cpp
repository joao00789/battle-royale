#include "scenes/LoadingScreen.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace br {

static const char* kTips[LoadingScreen::kTipCount] = {
    "Conclua missões diárias para ganhar recompensas!",
    "Tiros na cabeça causam muito mais dano.",
    "Toque no minimapa para abrir o mapa e marcar um destino.",
    "Segure o tiro perto do inimigo: a mira assistida puxa para o peito.",
    "Use o ponto vermelho, 2x, 4x ou a AWM conforme a distância.",
    "Agache e deite para virar um alvo mais difícil.",
    "Dentro das casas você encontra armas, munição e coletes.",
    "Toque em CORRER para correr; mexer no analógico volta a andar.",
};

const char* LoadingScreen::tip(int i) { return kTips[((i % kTipCount) + kTipCount) % kTipCount]; }

void LoadingScreen::draw(UiRenderer& ui, int W, int H, int bgTex, float progress, const std::string& label, int tipIndex, float alpha, float time) {
    const float w = float(W), h = float(H), u = h / 941.0f, cx = w * 0.5f;
    auto C = [&](float r, float g, float b, float a) { return Color{r, g, b, a * alpha}; };
    // fundo (cover)
    const float s = std::max(w / 1672.0f, h / 941.0f), bw = 1672.0f * s, bh = 941.0f * s;
    ui.image(bgTex, (w - bw) * 0.5f, (h - bh) * 0.5f, bw, bh, 0, 0, 1, 1, C(1, 1, 1, 1));
    // escurece a faixa de baixo para o texto ler bem
    for (int i = 0; i < 6; ++i) ui.rrect(0, h - (150.0f - float(i) * 22.0f) * u, w, (150.0f - float(i) * 22.0f) * u, 0, C(0.01f, 0.01f, 0.06f, 0.10f));
    // logo + legenda
    {
        const float lw = 545.0f * u, lh = lw * 232.0f / 566.0f;
        ui.image(4, cx - lw * 0.5f, 56.0f * u, lw, lh, 0, 0, 1, 1, C(1, 1, 1, 1));
        const char* t = "BATTLE ROYALE";
        float px = 23.0f * u, track = 13.0f * u, tw = 0.0f;
        for (const char* c = t; *c; ++c) tw += ui.textWidth(std::string(1, *c), px) + track;
        tw -= track;
        float x = cx - tw * 0.5f, y = 277.0f * u;
        for (const char* c = t; *c; ++c) { std::string g(1, *c); ui.text(x, y, px, g, C(1, 1, 1, 0.95f), 0); x += ui.textWidth(g, px) + track; }
    }
    // rotulo
    ui.text(cx, 808.0f * u, 28.0f * u, label, C(1, 1, 1, 1), 1);
    // barra
    {
        const float bwid = 1041.0f * u, x0 = cx - bwid * 0.5f, y0 = 855.0f * u, bh2 = 24.0f * u;
        const float p = std::min(1.0f, std::max(0.0f, progress));
        ui.rrect(x0, y0, bwid, bh2, bh2 * 0.5f, C(0.02f, 0.02f, 0.05f, 0.88f));
        const float in = 3.5f * u, fw = (bwid - 2 * in) * p;
        if (fw > 2.0f * u) {
            const float fh = bh2 - 2 * in, fr = fh * 0.5f;
            ui.rrect(x0 + in - 3 * u, y0 + in - 3 * u, fw + 6 * u, fh + 6 * u, fr + 3 * u, C(1, 0.1f, 0.1f, 0.22f));
            ui.rrect(x0 + in, y0 + in, fw, fh, fr, C(0.78f, 0.04f, 0.06f, 1));
            ui.rrect(x0 + in, y0 + in, fw, fh * 0.5f, fr, C(1, 0.45f, 0.38f, 0.45f));
            float sh = std::fmod(time * 0.55f, 1.4f) - 0.2f;   // brilho que passa pela barra
            float sx = x0 + in + sh * fw, sw = 70.0f * u;
            float a0 = std::max(sx, x0 + in), a1 = std::min(sx + sw, x0 + in + fw);
            if (a1 > a0 + 2.0f * u) ui.rrect(a0, y0 + in, a1 - a0, fh, fr, C(1, 1, 1, 0.22f));
        }
        ui.rrect(x0, y0, bwid, bh2, bh2 * 0.5f, C(1, 1, 1, 0.8f), 1.6f * u);
        char b[16]; std::snprintf(b, sizeof b, "%d%%", int(p * 100.0f + 0.5f));
        ui.text(x0 + bwid + 48.0f * u, 852.0f * u, 27.0f * u, b, C(1, 1, 1, 1), 1);
    }
    // dica
    {
        const float px = 23.0f * u;
        const std::string tp = LoadingScreen::tip(tipIndex), d = "Dica: ";
        const float iw = 32.0f * u, wd = ui.textWidth(d, px), wt = ui.textWidth(tp, px), x0 = cx - (iw + wd + wt) * 0.5f, y = 896.0f * u;
        ui.disc(x0 + 13.0f * u, y + 12.0f * u, 13.0f * u, C(1, 0.78f, 0.1f, 1));
        ui.text(x0 + 13.0f * u, y + 1.0f * u, 19.0f * u, "i", C(0.12f, 0.08f, 0.0f, 1), 1, false);
        ui.text(x0 + iw, y, px, d, C(1, 0.78f, 0.1f, 1), 0);
        ui.text(x0 + iw + wd, y, px, tp, C(1, 1, 1, 1), 0);
    }
}

}  // namespace br
