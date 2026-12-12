# Battle Royale 3D — Motor próprio

Jogo Battle Royale 3D para Android em C++17 + OpenGL ES 3.0, sem game engine.
Documento técnico: ver `docs/` (v1.1). Mapa de referência: ilha tropical low poly.

## Status
- **Fase 1 (fundação)**: escrita, ainda NÃO compilada nem testada em aparelho.
  NativeActivity + EGL + OpenGL ES 3.0, matemática própria, shader com luz/névoa,
  terreno ondulado de teste, cubos e câmera orbital por toque.

## Compilar
O APK sai pelo GitHub Actions (`.github/workflows/android-build.yml`):
suba o projeto ao GitHub, abra a aba Actions e baixe o artifact `battle-royale-debug-apk`.

## Estrutura
- `engine/` — motor (math, renderer, platform, ...)
- `game/` — código do jogo
- `android/` — projeto Gradle (usa o CMakeLists.txt da raiz)
- `assets/` — modelos, texturas, shaders
