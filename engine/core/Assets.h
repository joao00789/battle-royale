#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace br {
namespace assets {

// Leitura de arquivos empacotados com o jogo.
// Android: pasta android/app/src/main/assets (AAssetManager). PC (testes): pasta definida em setRootDir().
void setAndroidManager(void* aassetManager);      // chamado por android_main
void setRootDir(const std::string& dir);          // usado pelo harness de testes no PC
bool read(const char* path, std::vector<uint8_t>& out);
// Pasta gravavel (Android: internalDataPath) para configuracoes do usuario, ex.: posicao dos botoes do HUD.
void setWritableDir(const std::string& dir);
std::string writablePath(const char* name);

}  // namespace assets
}  // namespace br
