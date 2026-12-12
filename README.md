# Battle Royale 3D — Motor próprio

Jogo Battle Royale 3D para Android em C++17 + OpenGL ES 3.0, sem game engine.
Referência do mapa: ilha tropical low poly (praias, mar raso, vilas, estrada de terra).

## Status (versão 0.2 — mapa jogável)
Escrito, mas **ainda não compilado para Android nem testado em aparelho** (veja "Testes").

- Ilha procedural de 640 m: praias, mar raso turquesa com espuma, colinas, 4 vilas ligadas por trilhas de terra
- Árvores estilo anime (nuvens de folhas em formato de pipa, sombreamento suave), cerejeira rosa, palmeiras na praia
- Pedras facetadas com musgo, arbustos, flores, grama com vento, casas com telhado, chaminé, janelas e porta
- Jogador em forma de cápsula (viseira e mochila para ver a direção), corrida, pulo, colisão com terreno, árvores, pedras e casas
- Câmera em terceira pessoa
- HUD mobile: analógico virtual (esquerda, flutuante), arrastar a câmera (direita), botão de pulo, botão de corrida (liga/desliga), minimapa
- Céu com nuvens e sol, névoa, vento nas folhas e na grama, sombra circular sob o jogador, sombra falsa de objetos no chão

## Controles
- Esquerda da tela: analógico (toque e arraste)
- Direita da tela: arraste para girar a câmera
- Botão grande: pular · botão pequeno com setas duplas: correr (toque liga/desliga)

## Compilar
O APK sai pelo GitHub Actions (`.github/workflows/android-build.yml`): suba o projeto ao GitHub,
abra a aba Actions e baixe o artifact `battle-royale-debug-apk`.

## Testes feitos
Lógica em C++ rodada no PC (geração do mundo, modelos, sentido dos triângulos, simulação do jogador,
colisões, limite do mar). Todo o código foi verificado quanto a erros de sintaxe com cabeçalhos falsos.
**Não verificado:** compilação com NDK real, shaders GLSL no aparelho, desempenho (FPS) no celular.

## Estrutura
- `engine/` — math, renderer (Shader, Mesh, Renderer, UiRenderer), input (TouchControls), platform (EGL, main Android)
- `game/` — world (ilha), assets (modelos procedurais), player, camera, scenes
- `android/` — projeto Gradle (usa o CMakeLists.txt da raiz)
