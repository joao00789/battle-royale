#pragma once

namespace br {
namespace shaders {

// Todos os shaders: GLSL ES 3.00. Estilo "anime": sombreamento em faixas (cel shading) com sombras azuladas, realce quente,
// neblina com a cor do horizonte do ceu, agua em faixas com linhas de onda e espuma desenhadas.
extern const char* const kPropVS;
extern const char* const kPropFS;
extern const char* const kTerrainVS;
extern const char* const kTerrainFS;
extern const char* const kSkyVS;
extern const char* const kSkyFS;
extern const char* const kWaterVS;
extern const char* const kWaterFS;
extern const char* const kSkinVS;   // personagem com ossos
extern const char* const kSkinFS;
extern const char* const kLeafVS;   // folhas caindo (particulas)
extern const char* const kLeafFS;

}  // namespace shaders
}  // namespace br
