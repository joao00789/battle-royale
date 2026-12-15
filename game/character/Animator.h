#pragma once
#include "character/Quat.h"
#include "math/Math.h"

namespace br {

// Esqueleto de 17 ossos do personagem (criado em tools/asset_pipeline/convert_player.py; unidades do modelo: altura 1.0, frente +z, esquerda +x).
enum Bone { kHips, kSpine, kChest, kNeck, kHead, kUArmL, kFArmL, kHandL, kUArmR, kFArmR, kHandR,
            kThighL, kShinL, kFootL, kThighR, kShinR, kFootR, kBoneCount };

// Estado do jogo que decide a animacao (preenchido pelo Player / cena).
struct AnimInput {
    float speed = 0.0f;       // velocidade horizontal (m/s)
    float vy = 0.0f;          // velocidade vertical (m/s)
    bool grounded = true;
    bool swimming = false;
    bool crouching = false;
    bool prone = false;       // deitado (de bruços)
    bool armed = false;       // segurando arma
    bool aiming = false;      // mirando / atirando (arma levantada)
    bool inPlane = false;     // sentado no aviao
    bool freefall = false;    // queda livre
    bool parachute = false;   // paraquedas aberto
    bool dead = false;
};

// Animacao 100% procedural: cada estado define uma "pose" (rotacao local de cada osso); a pose exibida segue a pose alvo
// com suavizacao exponencial (mistura entre animacoes sem saltos). Bracos com arma usam IK de dois ossos (maos na arma).
// Estados: parado, andar, correr, agachar, andar agachado, pular, cair, nadar, boiar, mirar, atirar (recuo), recarregar,
// morrer, queda livre, paraquedas, sentado no aviao, acenar, dancar.
class Animator {
public:
    enum Emote { kNoEmote = 0, kWave = 1, kDance = 2 };

    Animator();
    void update(float dt, const AnimInput& in);
    void fire();               // recuo da arma
    void reload();             // inicia recarga (~2 s); ignorado se ja recarregando
    void hit();                // reacao a dano
    void emote(int id);        // kNoEmote cancela
    void snap();               // pula a suavizacao (usar ao trocar de cena / testes)

    bool reloading() const { return reloadT_ >= 0.0f; }
    float reloadProgress() const { return reloadT_ < 0.0f ? 0.0f : reloadT_ / kReloadTime; }
    bool weaponVisible() const { return weaponVisible_; }

    // matrizes de pele (espaco do modelo): v_final = skin[osso] * v_original
    const Mat4* skin() const { return skin_; }
    // arma no espaco do modelo (origem = empunhadura; frente = +z)
    const Mat4& weaponMatrix() const { return weapon_; }
    Vec3 muzzleModel() const;  // ponta do cano, espaco do modelo (para disparo/efeitos)

    static const Vec3 kJoint[kBoneCount];
    static const int kParent[kBoneCount];
    static constexpr float kReloadTime = 2.0f;

private:
    struct Pose { Quat q[kBoneCount]; Vec3 hips; Quat foot[2]; bool useIk[2] = {false, false}; Vec3 ikT[2]; };
    void buildTarget(const AnimInput& in, Pose& p);
    void evaluate(bool ik);
    Pose cur_, target_;
    Mat4 skin_[kBoneCount];
    Mat4 weapon_;
    float time_ = 0.0f, phase_ = 0.0f, aimK_ = 0.0f, recoil_ = 0.0f, reloadT_ = -1.0f, hitK_ = 0.0f, emoteT_ = 0.0f;
    float airT_ = 0.0f, landK_ = 0.0f, minVy_ = 0.0f, proneK_ = 0.0f, stanceT_ = 0.0f;
    bool wasGrounded_ = true, lastCrouch_ = false, lastProne_ = false;
    int emote_ = kNoEmote;
    bool weaponVisible_ = false, first_ = true;
    AnimInput in_;
};

}  // namespace br
