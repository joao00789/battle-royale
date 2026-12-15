#include "character/Animator.h"
#include <algorithm>
#include <cmath>

namespace br {

const Vec3 Animator::kJoint[kBoneCount] = {
    {0, -0.07f, 0}, {0, 0.02f, 0}, {0, 0.14f, 0}, {0, 0.27f, 0}, {0, 0.35f, 0},
    {0.075f, 0.262f, 0}, {0.265f, 0.258f, 0}, {0.375f, 0.256f, 0},
    {-0.075f, 0.262f, 0}, {-0.265f, 0.258f, 0}, {-0.375f, 0.256f, 0},
    {0.06f, -0.085f, 0}, {0.065f, -0.285f, 0}, {0.068f, -0.455f, 0},
    {-0.06f, -0.085f, 0}, {-0.065f, -0.285f, 0}, {-0.068f, -0.455f, 0}};
const int Animator::kParent[kBoneCount] = {-1, 0, 1, 2, 3, 2, 5, 6, 2, 8, 9, 0, 11, 12, 0, 14, 15};

namespace {
constexpr float kPiF = 3.14159265f;
Quat armQ(int side, const Vec3& dir) { return qfromTo(Vec3(float(side), 0, 0), dir); }
Quat foreQ(int side, float flex) { return qfromTo(Vec3(float(side), 0, 0), Vec3(float(side) * std::cos(flex), 0, std::sin(flex))); }
Quat thighQ(int side, float fwd, float out = 0.0f) {
    return qfromTo(Vec3(0, -1, 0), Vec3(float(side) * std::sin(out), -std::cos(fwd) * std::cos(out), std::sin(fwd)));
}
Quat shinQ(float flex) { return qfromTo(Vec3(0, -1, 0), Vec3(0, -std::cos(flex), -std::sin(flex))); }
Quat rx(float a) { return qaxis(Vec3(1, 0, 0), a); }
Quat ry(float a) { return qaxis(Vec3(0, 1, 0), a); }
Quat rz(float a) { return qaxis(Vec3(0, 0, 1), a); }
int idx(int side, int l, int r) { return side > 0 ? l : r; }
}  // namespace

Animator::Animator() {
    for (int i = 0; i < kBoneCount; ++i) skin_[i] = Mat4::identity();
    weapon_ = Mat4::identity();
    buildTarget(in_, target_);
    cur_ = target_;
}

void Animator::fire() { recoil_ = 1.0f; }
void Animator::reload() { if (reloadT_ < 0.0f) reloadT_ = 0.0f; }
void Animator::hit() { hitK_ = 1.0f; }
void Animator::emote(int id) { emote_ = id; emoteT_ = 0.0f; }
void Animator::snap() { first_ = true; }

Vec3 Animator::muzzleModel() const {
    const float* m = weapon_.m;
    Vec3 l(0.0f, 0.02f, 0.34f);
    return Vec3(m[0] * l.x + m[4] * l.y + m[8] * l.z + m[12], m[1] * l.x + m[5] * l.y + m[9] * l.z + m[13], m[2] * l.x + m[6] * l.y + m[10] * l.z + m[14]);
}

void Animator::buildTarget(const AnimInput& in, Pose& p) {
    for (int i = 0; i < kBoneCount; ++i) p.q[i] = Quat{};
    p.hips = Vec3(0, 0, 0);
    p.foot[0] = p.foot[1] = Quat{};
    p.useIk[0] = p.useIk[1] = false;
    const float t = time_, ph = phase_;
    auto arms = [&](float fwdL, float fwdR, float outL, float outR, float flexL, float flexR) {
        p.q[kUArmL] = armQ(1, Vec3(outL, -std::cos(fwdL), std::sin(fwdL)));
        p.q[kUArmR] = armQ(-1, Vec3(-outR, -std::cos(fwdR), std::sin(fwdR)));
        p.q[kFArmL] = foreQ(1, flexL);
        p.q[kFArmR] = foreQ(-1, flexR);
    };
    auto legs = [&](float aL, float aR, float kL, float kR, float out) {
        p.q[kThighL] = thighQ(1, aL, out); p.q[kThighR] = thighQ(-1, aR, out);
        p.q[kShinL] = shinQ(kL); p.q[kShinR] = shinQ(kR);
    };

    const bool prone = in.swimming && in.speed > 0.35f;
    if (in.dead) {
        // cai de costas e fica deitado
        p.q[kHips] = rx(-1.5f);
        p.hips = Vec3(0, -0.32f, 0);
        arms(0.0f, 0.0f, 0.45f, 0.45f, 0.3f, 0.2f);
        legs(0.1f, -0.05f, 0.25f, 0.1f, 0.18f);
        p.q[kHead] = ry(0.3f);
        return;
    }
    if (in.inPlane) {
        p.hips = Vec3(0, -0.17f, 0);
        legs(1.5f, 1.5f, 1.45f, 1.45f, 0.08f);
        arms(0.55f, 0.55f, 0.18f, 0.18f, 0.9f, 0.9f);
        p.q[kSpine] = rx(0.03f);
        p.q[kHead] = ry(0.25f * std::sin(t * 0.35f));
        return;
    }
    if (in.parachute) {
        float sw = std::sin(t * 1.1f);
        p.hips = Vec3(0, 0.0f, 0);
        p.q[kHips] = rx(-0.12f) ; p.q[kSpine] = rz(0.05f * sw);
        arms(0.0f, 0.0f, 0.0f, 0.0f, 0.2f, 0.2f);
        p.q[kUArmL] = armQ(1, Vec3(0.30f, 1.0f, 0.1f)); p.q[kUArmR] = armQ(-1, Vec3(-0.30f, 1.0f, 0.1f));
        p.q[kFArmL] = foreQ(1, 0.25f); p.q[kFArmR] = foreQ(-1, 0.25f);
        legs(0.25f + 0.08f * sw, 0.12f - 0.08f * sw, 0.5f, 0.35f, 0.06f);
        return;
    }
    if (in.freefall) {
        // barriga para baixo, bracos e pernas abertos
        float fl = std::sin(t * 7.0f);
        p.q[kHips] = rx(1.45f);
        p.hips = Vec3(0, 0.02f, 0);
        p.q[kHead] = rx(-1.0f);
        p.q[kUArmL] = armQ(1, Vec3(1.0f, 0.35f + 0.06f * fl, 0.05f)); p.q[kUArmR] = armQ(-1, Vec3(-1.0f, 0.35f - 0.06f * fl, 0.05f));
        p.q[kFArmL] = foreQ(1, 0.5f); p.q[kFArmR] = foreQ(-1, 0.5f);
        legs(-0.35f, -0.35f, 0.35f + 0.05f * fl, 0.35f - 0.05f * fl, 0.35f);
        p.foot[0] = p.foot[1] = rx(-0.9f);
        return;
    }
    if (in.swimming) {
        if (prone) {
            // crawl: bracos alternados, pernas batendo
            p.q[kHips] = rx(1.38f);
            p.hips = Vec3(0, 0.20f, 0);
            p.q[kHead] = rx(-0.95f);
            p.q[kSpine] = rz(0.12f * std::sin(ph));
            for (int s = 1; s >= -1; s -= 2) {
                float psi = ph + (s > 0 ? 0.0f : kPiF);
                float c = std::cos(psi), sn = std::sin(psi);
                Quat ua = armQ(s, Vec3(float(s) * 0.35f, c, sn));
                p.q[idx(s, kUArmL, kUArmR)] = ua;
                p.q[idx(s, kFArmL, kFArmR)] = foreQ(s, 0.25f + 0.9f * std::max(0.0f, -sn));
                float k = std::sin(2.0f * ph + (s > 0 ? 0.0f : kPiF));
                p.q[idx(s, kThighL, kThighR)] = thighQ(s, 0.30f * k - 0.05f, 0.05f);
                p.q[idx(s, kShinL, kShinR)] = shinQ(0.25f + 0.25f * (k > 0 ? 1.0f : 0.0f));
            }
            p.foot[0] = p.foot[1] = rx(-0.8f);
        } else {
            // boiando: em pe na agua, bracos remando devagar, pernas pedalando
            float b = std::sin(t * 2.0f);
            p.hips = Vec3(0, 0.0f, 0);
            p.q[kUArmL] = armQ(1, Vec3(1.0f, -0.55f + 0.2f * b, 0.35f));
            p.q[kUArmR] = armQ(-1, Vec3(-1.0f, -0.55f - 0.2f * b, 0.35f));
            p.q[kFArmL] = foreQ(1, 0.7f); p.q[kFArmR] = foreQ(-1, 0.7f);
            legs(0.55f * std::sin(t * 2.2f), -0.55f * std::sin(t * 2.2f), 0.7f + 0.4f * std::sin(t * 2.2f + 1.2f), 0.7f - 0.4f * std::sin(t * 2.2f + 1.2f), 0.12f);
            p.q[kSpine] = rx(0.05f);
        }
        return;
    }
    if (!in.grounded) {
        // pulo: decolagem (pernas esticadas) -> subida (joelhos recolhidos, bracos para cima) -> descida (pernas esticando, bracos abertos)
        float w = smoothstepf(2.5f, -3.0f, in.vy);          // 0 = subindo, 1 = caindo
        float tuck = smoothstepf(0.0f, 0.22f, airT_);        // recolhe depois da decolagem
        float thR = lerpf(0.15f + 0.6f * tuck, 0.40f, w), thL = lerpf(0.30f + 0.55f * tuck, 0.05f, w);
        float knR = lerpf(0.25f + 1.25f * tuck, 0.45f, w), knL = lerpf(0.30f + 1.0f * tuck, 0.25f, w);
        legs(thL, thR, knL, knR, 0.08f);
        p.foot[0] = p.foot[1] = rx(lerpf(-0.5f, -0.1f, w));  // ponta dos pes para baixo ao subir
        p.q[kUArmL] = armQ(1, Vec3(lerpf(0.75f, 1.0f, w), lerpf(0.40f, 0.15f, w), lerpf(0.35f, 0.05f, w)));
        p.q[kUArmR] = armQ(-1, Vec3(-lerpf(0.75f, 1.0f, w), lerpf(0.40f, 0.15f, w), lerpf(0.35f, 0.05f, w)));
        p.q[kFArmL] = foreQ(1, lerpf(0.3f, 0.2f, w)); p.q[kFArmR] = foreQ(-1, lerpf(0.3f, 0.2f, w));
        p.q[kSpine] = rx(lerpf(0.14f, 0.0f, w));
        p.q[kHead] = rx(-0.08f);
        p.hips = Vec3(0, lerpf(0.0f, 0.0f, w), 0);
        return;
    }

    // ---- no chao
    const float sp = in.speed;
    const float mv = smoothstepf(0.05f, 0.7f, sp);
    const float A = clampf(sp / 4.4f, 0.0f, 1.0f);
    const float run = smoothstepf(3.2f, 4.2f, sp);
    const float breath = std::sin(t * 1.7f);

    // aterrissagem: amortece (agacha rapido e levanta), proporcional a velocidade da queda
    const float land = landK_;
    auto crouchPose = [&](float k, float swing) {   // k = 0 em pe, 1 agachado fundo
        // pe sob o quadril: coxa 66 graus a frente, joelho 95 graus, quadril para tras, tronco inclinado, cabeca erguida
        float a = lerpf(0.0f, 1.15f, k), kn = lerpf(0.0f, 1.65f, k);
        legs(a + swing, a - swing, kn - 0.35f * std::max(0.0f, std::cos(ph)) * mv * k, kn - 0.35f * std::max(0.0f, -std::cos(ph)) * mv * k, lerpf(0.03f, 0.13f, k));
        p.hips = Vec3(0, -0.139f * k, -0.10f * k);
        p.q[kSpine] = rx(0.34f * k);
        p.q[kChest] = rx(0.12f * k);
        p.q[kHead] = rx(-0.42f * k);
    };
    if (in.prone) {
        float mvp = smoothstepf(0.05f, 0.5f, sp), cw = std::sin(ph) * mvp;
        p.q[kHips] = rx(1.5708f);
        p.hips = Vec3(0, -0.372f, 0.0f);
        p.q[kSpine] = rx(-0.30f); p.q[kChest] = rx(-0.25f);
        p.q[kHead] = rx(-0.85f);
        legs(-0.05f + 0.25f * cw, -0.05f - 0.25f * cw, 0.12f + 0.6f * std::max(0.0f, cw), 0.12f + 0.6f * std::max(0.0f, -cw), 0.10f);
        p.foot[0] = p.foot[1] = rx(-1.0f);
        // bracos: maos a frente da cabeca, puxando alternadamente ao rastejar (IK no referencial do peito: y = para frente, z = para o chao)
        p.useIk[0] = p.useIk[1] = true;
        p.ikT[0] = Vec3(0.14f, 0.28f + 0.07f * cw, 0.07f);
        p.ikT[1] = Vec3(-0.14f, 0.28f - 0.07f * cw, 0.07f);
        return;
    }
    if (in.crouching) {
        float amp = (0.14f + 0.08f * A) * mv;
        crouchPose(1.0f, std::sin(ph) * amp);
        p.hips.y += -0.01f * std::fabs(std::sin(ph)) * mv;
        arms(0.35f - std::sin(ph) * amp, 0.35f + std::sin(ph) * amp, 0.18f, 0.18f, 0.95f, 0.95f);
        return;
    }

    float aL = std::sin(ph) * (0.25f + 0.5f * A) * mv;
    float aR = -aL;
    auto knee = [&](float phase) { return (0.10f + (0.30f + 0.9f * run) * std::max(0.0f, std::cos(phase)) * mv + 0.25f * run * mv); };
    legs(aL, aR, knee(ph), knee(ph + kPiF), 0.03f);
    float bL = -aL * 1.1f, bR = -aR * 1.1f;
    float flex = 0.22f + (0.25f + 0.85f * run) * mv + 0.02f * breath;
    arms(bL, bR, 0.16f + 0.1f * mv, 0.16f + 0.1f * mv, flex, flex);
    p.hips = Vec3(0, -0.012f * std::fabs(std::sin(ph)) * A * mv - 0.0015f * breath * (1.0f - mv), 0);
    p.q[kHips] = qmul(ry(0.10f * std::sin(ph) * A * mv), rz(0.03f * std::sin(ph) * mv));
    p.q[kSpine] = qmul(rx(0.03f + 0.20f * run + 0.1f * A * mv + 0.012f * breath * (1.0f - mv)), ry(-0.14f * std::sin(ph) * A * mv));
    p.q[kHead] = qmul(ry(0.04f * std::sin(t * 0.5f) * (1.0f - mv)), rx(-0.05f - 0.08f * run));

    if (land > 0.02f) {   // amortecimento do pouso sobre a pose normal
        float k = land;
        float a = 1.0f * k, kn = 1.5f * k;
        legs(a, a, kn, kn, 0.1f);
        p.hips = Vec3(0, -0.12f * k, -0.08f * k);
        p.q[kSpine] = rx(0.3f * k);
        p.q[kHead] = rx(-0.3f * k);
        arms(0.5f * k, 0.5f * k, 0.3f, 0.3f, 0.6f * k + 0.2f, 0.6f * k + 0.2f);
    }
    if (emote_ == kWave && mv < 0.1f && !in.armed) {
        float e = smoothstepf(0.0f, 0.35f, emoteT_);
        p.q[kUArmR] = qnlerp(p.q[kUArmR], armQ(-1, Vec3(-0.5f, 1.0f, 0.05f)), e);
        p.q[kFArmR] = qnlerp(p.q[kFArmR], foreQ(-1, 0.4f + 0.7f * std::sin(emoteT_ * 9.0f)), e);
        p.q[kHead] = rz(-0.12f * e);
    } else if (emote_ == kDance && mv < 0.1f && !in.armed) {
        float b = std::sin(emoteT_ * 7.0f);
        p.hips = Vec3(0, -0.03f + 0.025f * std::fabs(b), 0);
        p.q[kHips] = ry(0.35f * std::sin(emoteT_ * 3.5f));
        p.q[kSpine] = rz(0.12f * b);
        float ua = std::sin(emoteT_ * 3.5f);
        p.q[kUArmL] = armQ(1, Vec3(0.5f, 0.9f * (ua > 0 ? 1.0f : -0.3f), 0.2f)); p.q[kUArmR] = armQ(-1, Vec3(-0.5f, 0.9f * (ua < 0 ? 1.0f : -0.3f), 0.2f));
        p.q[kFArmL] = foreQ(1, 0.8f); p.q[kFArmR] = foreQ(-1, 0.8f);
        legs(0.3f * b, -0.3f * b, 0.5f + 0.4f * std::max(0.0f, b), 0.5f + 0.4f * std::max(0.0f, -b), 0.15f);
    }
}

void Animator::update(float dt, const AnimInput& in) {
    if (dt > 0.1f) dt = 0.1f;
    in_ = in;
    time_ += dt;
    if (emote_ != kNoEmote) {
        emoteT_ += dt;
        if (in.speed > 0.3f || !in.grounded || in.dead || emoteT_ > 6.0f) emote_ = kNoEmote;
    }
    float rate = 0.0f;
    if (in.swimming) rate = in.speed > 0.35f ? 4.2f + in.speed * 0.8f : 0.0f;
    else if (in.prone) rate = in.speed * 5.0f;
    else if (in.crouching) rate = in.speed * 2.6f;
    else rate = in.speed * 2.3f;
    phase_ += dt * rate;
    // pulo / pouso
    if (!in.grounded && !in.swimming) { airT_ += dt; minVy_ = std::min(minVy_, in.vy); wasGrounded_ = false; }
    else {
        if (!wasGrounded_ && !in.swimming) landK_ = clampf(-minVy_ / 9.0f, 0.35f, 1.0f);
        wasGrounded_ = true; airT_ = 0.0f; minVy_ = 0.0f;
    }
    landK_ *= std::exp(-dt * 7.0f);
    proneK_ += ((in.prone && weaponVisible_ ? 1.0f : 0.0f) - proneK_) * (1.0f - std::exp(-dt * 9.0f));
    if (in.crouching != lastCrouch_ || in.prone != lastProne_) stanceT_ = 0.45f;   // troca de postura: mistura mais lenta (transicao visivel)
    lastCrouch_ = in.crouching; lastProne_ = in.prone;
    stanceT_ = std::max(0.0f, stanceT_ - dt);
    if (phase_ > 1000.0f) phase_ -= 1000.0f * 1.0f;

    weaponVisible_ = in.armed && !(in.swimming || in.freefall || in.parachute || in.inPlane || in.dead);
    float aimTarget = (in.aiming && weaponVisible_) ? 1.0f : 0.0f;
    aimK_ += (aimTarget - aimK_) * (1.0f - std::exp(-dt * 12.0f));
    recoil_ *= std::exp(-dt * 16.0f);
    hitK_ *= std::exp(-dt * 7.0f);
    if (reloadT_ >= 0.0f) { reloadT_ += dt; if (reloadT_ >= kReloadTime || !weaponVisible_) reloadT_ = -1.0f; }

    buildTarget(in, target_);
    float k = in.dead ? 4.0f : (in.freefall || in.parachute ? 7.0f : (stanceT_ > 0.0f ? 7.5f : 14.0f));
    float a = first_ ? 1.0f : 1.0f - std::exp(-dt * k);
    first_ = false;
    for (int i = 0; i < kBoneCount; ++i) cur_.q[i] = qnlerp(cur_.q[i], target_.q[i], a);
    cur_.hips = lerp(cur_.hips, target_.hips, a);
    for (int i = 0; i < 2; ++i) { cur_.useIk[i] = target_.useIk[i]; cur_.ikT[i] = lerp(cur_.ikT[i], target_.ikT[i], a); }
    cur_.foot[0] = qnlerp(cur_.foot[0], target_.foot[0], a);
    cur_.foot[1] = qnlerp(cur_.foot[1], target_.foot[1], a);
    evaluate(weaponVisible_);
}

void Animator::evaluate(bool ik) {
    struct Xf { Quat r; Vec3 p; } w[kBoneCount];
    Pose p = cur_;
    p.q[kSpine] = qmul(p.q[kSpine], rx(-0.25f * hitK_));
    p.q[kHead] = qmul(p.q[kHead], rx(-0.2f * hitK_));
    if (ik) p.q[kSpine] = qmul(p.q[kSpine], qmul(rx(-0.05f * recoil_), ry(-0.12f * aimK_)));
    w[kHips] = {p.q[kHips], kJoint[kHips] + p.hips};
    auto child = [&](int b) {
        int pa = kParent[b];
        w[b].r = qmul(w[pa].r, p.q[b]);
        w[b].p = w[pa].p + qrot(w[pa].r, kJoint[b] - kJoint[pa]);
    };
    child(kSpine); child(kChest); child(kNeck); child(kHead);

    weapon_ = Mat4::identity();
    if (ik) {
        // quadro da arma (relativo ao peito): ao lado do quadril na posicao "baixada", no ombro quando mira
        float aim = aimK_;
        Vec3 pc(-0.07f, 0.11f, 0.10f), pa(-0.035f, 0.252f, 0.125f);
        Vec3 fp = lerp(pc, pa, aim);
        fp.z -= 0.028f * recoil_;
        Quat fq = qmul(qmul(ry(0.25f * (1.0f - aim)), rx(0.6f * (1.0f - aim) - 0.09f * recoil_)), rz(0.0f));
        float rl = reloadProgress();
        if (reloadT_ >= 0.0f) { fq = qmul(fq, qmul(rx(-0.35f * std::sin(rl * kPiF)), rz(0.3f * std::sin(rl * kPiF)))); }
        // deitado: arma a frente da cabeca, apontando para frente (eixo y do peito)
        fp = lerp(fp, Vec3(-0.03f, 0.14f + 0.27f, 0.05f), proneK_);
        fq = qnlerp(fq, rx(-1.5708f), proneK_);
        Quat Wr = qmul(w[kChest].r, fq);
        {   // nivela o cano com o horizonte (o tronco inclinado agachado/deitado nao deve apontar a arma para o chao)
            Vec3 f = qrot(Wr, Vec3(0, 0, 1));
            Vec3 flat = normalize(Vec3(f.x, 0.0f, f.z));
            float lv = std::fmax(aim * 0.85f, proneK_);
            Wr = qmul(qnlerp(Quat{}, qfromTo(f, flat), lv), Wr);
        }
        Vec3 Wp = w[kChest].p + qrot(w[kChest].r, fp - kJoint[kChest]);
        auto toW = [&](const Vec3& l) { return Wp + qrot(Wr, l); };
        Vec3 gripR = toW(Vec3(0.0f, -0.05f, -0.035f));
        Vec3 fore = toW(Vec3(0.0f, -0.03f, 0.115f));
        Vec3 gripL = fore;
        if (reloadT_ >= 0.0f) {
            Vec3 mag = toW(Vec3(0.0f, -0.12f, 0.05f));
            Vec3 belt = w[kChest].p + qrot(w[kChest].r, Vec3(0.085f, -0.07f, 0.11f));
            if (rl < 0.2f) gripL = lerp(fore, mag, smoothstepf(0.0f, 0.2f, rl));
            else if (rl < 0.45f) gripL = lerp(mag, belt, smoothstepf(0.2f, 0.45f, rl));
            else if (rl < 0.7f) gripL = lerp(belt, mag, smoothstepf(0.45f, 0.7f, rl));
            else gripL = lerp(mag, fore, smoothstepf(0.7f, 0.9f, rl));
        }
        for (int s = 1; s >= -1; s -= 2) {
            int ua = idx(s, kUArmL, kUArmR), fa = ua + 1, ha = ua + 2;
            Vec3 S = w[kChest].p + qrot(w[kChest].r, kJoint[ua] - kJoint[kChest]);
            float L1 = length(kJoint[fa] - kJoint[ua]), L2 = length(kJoint[ha] - kJoint[fa]);
            Vec3 tgt = s > 0 ? gripL : gripR;
            Vec3 d = tgt - S;
            float dist = clampf(length(d), 0.06f, (L1 + L2) * 0.995f);
            Vec3 dir = normalize(d);
            float a = (L1 * L1 - L2 * L2 + dist * dist) / (2.0f * dist);
            float h = std::sqrt(std::fmax(0.0f, L1 * L1 - a * a));
            Vec3 pole = qrot(w[kChest].r, Vec3(float(s) * 0.5f, -1.0f, -0.3f));
            pole = normalize(pole - dir * dot(pole, dir));
            Vec3 elbow = S + dir * a + pole * h, wrist = S + dir * dist;
            Quat ru = qfromTo(Vec3(float(s), 0, 0), elbow - S);
            Quat rf = qfromTo(Vec3(float(s), 0, 0), wrist - elbow);
            w[ua] = {ru, S}; w[fa] = {rf, elbow}; w[ha] = {rf, wrist};
        }
        weapon_ = qmat(Wr, Wp);
    } else {
        for (int s = 1; s >= -1; s -= 2) {
            int ua = idx(s, kUArmL, kUArmR), fa = ua + 1, ha = ua + 2, si = s > 0 ? 0 : 1;
            if (!p.useIk[si]) { child(ua); child(fa); child(ha); continue; }
            Vec3 S = w[kChest].p + qrot(w[kChest].r, kJoint[ua] - kJoint[kChest]);
            float L1 = length(kJoint[fa] - kJoint[ua]), L2 = length(kJoint[ha] - kJoint[fa]);
            Vec3 tgt = w[kChest].p + qrot(w[kChest].r, p.ikT[si]);
            Vec3 d = tgt - S; float dist = clampf(length(d), 0.06f, (L1 + L2) * 0.995f); Vec3 dir = normalize(d);
            float a = (L1 * L1 - L2 * L2 + dist * dist) / (2.0f * dist), h = std::sqrt(std::fmax(0.0f, L1 * L1 - a * a));
            Vec3 pole = qrot(w[kChest].r, Vec3(float(s) * 1.0f, -0.2f, 0.4f));   // cotovelo para fora
            pole = normalize(pole - dir * dot(pole, dir));
            Vec3 elbow = S + dir * a + pole * h, wrist = S + dir * dist;
            Quat ru = qfromTo(Vec3(float(s), 0, 0), elbow - S), rf = qfromTo(Vec3(float(s), 0, 0), wrist - elbow);
            w[ua] = {ru, S}; w[fa] = {rf, elbow}; w[ha] = {rf, wrist};
        }
    }
    for (int s = 1; s >= -1; s -= 2) {
        int th = idx(s, kThighL, kThighR), sh = th + 1, ft = th + 2;
        child(th); child(sh); child(ft);
        w[ft].r = qmul(w[kHips].r, p.foot[s > 0 ? 0 : 1]);
    }
    for (int b = 0; b < kBoneCount; ++b) skin_[b] = qmat(w[b].r, w[b].p) * Mat4::translate(Vec3(-kJoint[b].x, -kJoint[b].y, -kJoint[b].z));
}

}  // namespace br
