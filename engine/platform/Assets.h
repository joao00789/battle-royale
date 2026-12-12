#pragma once
#include <cstdint>
#include <vector>

namespace br {
namespace assets {

// Android: guarda o AAssetManager (passe app->activity->assetManager). No PC (testes) o argumento e ignorado.
void setAndroidManager(void* assetManager);

// Le um arquivo da pasta de assets do APK (android/app/src/main/assets). No PC le de $BR_ASSETS (padrao:
// android/app/src/main/assets/). Retorna false se nao achar.
bool read(const char* name, std::vector<uint8_t>& out);

}  // namespace assets
}  // namespace br
