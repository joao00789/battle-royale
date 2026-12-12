#pragma once
#include <string>
#include <vector>

namespace br {
namespace mapedit {

// Ferramentas do editor de mapa (a ordem e a mesma dos botoes do painel debug)
enum Tool { kRaise, kLower, kMountain, kFlatten, kSmooth, kGrass, kSand, kRock, kTrail, kClearPaint, kToolCount };
const char* toolName(int tool);  // nome usado no .txt (SUBIR, BAIXAR, MONTANHA...)

// Uma alteracao = uma ferramenta + parametros + lista de pontos (x,z,x,z,...) em metros
struct Op {
    int tool = kRaise;
    float radius = 20.0f, strength = 1.0f, height = 15.0f;
    std::vector<float> pts;
};

// Area (em metros) que mudou e precisa ter a malha do terreno refeita
struct Rect {
    float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
    bool valid() const { return x1 >= x0 && z1 >= z0; }
    void add(float x, float z, float r);
    void merge(const Rect& o);
};

void init();  // calcula a grade base do terreno (chamar uma vez, antes de World::generate)
float heightDelta(float x, float z);  // quanto o chao foi subido/baixado neste ponto (somado em World::height)
int paintAt(float x, float z);        // 0 = cor automatica, 1 grama, 2 areia, 3 rocha, 4 trilha

void dab(const Op& op, float x, float z, Rect& dirty);  // aplica a ferramenta em um ponto
void commit(const Op& op);                              // registra a alteracao (para salvar e desfazer)
bool undo(Rect& dirty);                                 // desfaz a ultima alteracao
void clearAll(Rect& dirty);                             // apaga todas as alteracoes
int count();

std::string toText();                      // texto do .txt (so ASCII)
bool saveFile(const std::string& path);    // grava o .txt
bool loadFile(const std::string& path);    // le o .txt e refaz as alteracoes (chamar antes de World::generate)

}  // namespace mapedit
}  // namespace br
