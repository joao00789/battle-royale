# RUFIRE — Battle Royale 3D (motor próprio)

Jogo Battle Royale 3D para Android em C++17 + OpenGL ES 3.0 (GLSL ES 3.00), **sem game engine**.
Direção de arte: natureza estilo anime (inspiração Ghibli): cel shading em 3 faixas, cores vivas, água "desenhada".

## Status (versão 0.3 — vegetação, água, mar e casas enterráveis)
**Nunca foi compilado com o NDK nem rodado em aparelho Android.** Foi compilado e testado no PC (Mesa llvmpipe, GLES 3.2 por software). Veja "Testes".

- Mapa de **1280 m** (ilha ~800 m): praias, 3 montanhas, 3 lagos, 2 lagoas, 3 rios + 1 riacho que descem até o mar, 8 vilas (52 casas) ligadas por trilhas
- **Céu**: o panorama `anime-day-cloudy` (assets/skybox), a névoa usa a cor do horizonte do próprio céu
- **Árvores**: 7 variantes (redonda grande, alta, larga, pequena, tronco torto, densa, cerejeira) com raízes, galhos, copas de volumes + folhas em recorte (4 tons, realce amarelo-limão), LOD; palmeiras (2)
- **Vegetação**: grama (3) e grama alta (2) com vento, arbustos (3), flores (3), samambaias (2), cogumelos (3), cobertura de chão/folhas/galhos (4), plantas tropicais (2), juncos e vitórias-régias (2)
- **Pedras** (8 variantes: musgo, enterradas, grupos, de margem…) e **troncos caídos** (4), com colisão calculada a partir da malha real
- **Casas entráveis** (4 tipos grandes: 3 retangulares de ~10 a 14 m e a casa em L de 14 x 12 m com teto plano, escada externa até o telhado andável e quartinho em cima): sem porta (vão aberto), piso, telhado fechado, janelas, chaminé, 3 caixas de loot por casa (`World::lootSpots()`)
- **Água** (shader próprio por tipo: oceano, lago, lagoa, rio/riacho): profundidade por pixel lida do terreno, faixas de cor raso→fundo, ondas somadas, reflexo estilizado do céu, brilho do sol, linhas de onda desenhadas, espuma na margem
- **Qualidade Baixa/Média/Alta** (`engine/renderer/Quality.h`): densidade da vegetação, distâncias de desenho, LOD, resolução do céu, malha e efeitos da água
- **Nado**: o jogador entra em água funda (mar, lagos, rios), nada na superfície e sai pelas margens
- Jogador (cápsula), câmera 3ª pessoa, HUD mobile (analógico, câmera, pulo, correr, minimapa)

## Como ver a cena de demonstração
O jogo já nasce na **área de demonstração**, na margem leste do lago principal (-215, -40): lago com areia, árvores grandes e pequenas, grama baixa/alta, arbustos, flores, pedras e rochas com musgo, toras caídas, samambaias, plantas de água, e a primeira vila ao lado. Há casas para entrar andando para oeste/nordeste.

## Controles
Esquerda: analógico · Direita: arrastar para girar a câmera · botão grande: pular · botão pequeno: correr (liga/desliga)

## Compilar
APK pelo GitHub Actions (`.github/workflows/android-build.yml`) → artifact `battle-royale-debug-apk`.

## Testes (o que foi e o que NÃO foi feito)
Feitos no PC com `tools/pc_harness/build_and_run.sh` (usa o `Renderer`/`World`/`Player` reais):
- compilação de todo `engine/` e `game/` (sem `platform/` e `scenes/`) com `-Wall -Wextra`, sem erros
- todos os shaders compilam e linkam (GLES 3.2 Mesa); `glGetError` = 0 ao final
- capturas de câmera: spawn, demo, lago, árvore, pedra, casa (frente/fundo/lado/dentro), praia, mar, céu
- lógica: objetos flutuando/enterrados (0), objetos dentro de casas (0), jogador chega ao loot passando pela porta (156/156), paredes bloqueiam, colisão de pedras (400/400), casas sobrepostas (0), escada/telhado/quartinho das casas em L (12/12), água funda bloqueia o jogador
**Não feitos:** compilação com NDK, execução em Android, FPS e memória em aparelho. Números de tempo de quadro obtidos no PC são por software e **não representam** o celular.

## Estrutura
- `engine/` — math, core (Assets/Log), renderer (Shader, Texture, Mesh, Renderer, Quality, UiRenderer), input, platform (EGL, Android)
- `game/world/` — World (grade de alturas), TerrainRenderer (LOD), HouseSpec · `game/water/` — WaterBodies, WaterRenderer
- `game/vegetation/` — Scatter (distribuição), VegetationRenderer (instancing) · `game/environment/` — SkyRenderer
- `game/assets/` — modelos procedurais (árvores, plantas, pedras/toras, casas) · `game/shaders/` — todos os shaders
- `game/player`, `game/camera`, `game/scenes` · `tools/pc_harness/` — testes no PC (fora do APK)

## v0.5 — novidades
- Árvores do usuário (GLB) com vento e folhas caindo; personagem do usuário com esqueleto e ~20 animações procedurais; HUD estilo Free Fire com botão de tiro móvel (botão HUD → arrastar → Salvar); avião do usuário com queda livre e paraquedas; armas, itens e recarga. Detalhes em `CONTEXTO.md`.
- Conversores: `tools/asset_pipeline/convert_trees.py`, `convert_player.py`, `convert_plane.py` (Python + numpy + PIL).
- NÃO testado: build Android (NDK), FPS/memória em aparelho, toque real. Sem inimigos/bots nem multiplayer.
