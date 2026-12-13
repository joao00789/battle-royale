# CONTEXTO DO PROJETO — Battle Royale 3D (motor próprio C++17 / OpenGL ES 3.0)
(Atualizar a cada alteração. Idioma do usuário: português do Brasil.)

## Regras
- Sem Unity/Unreal/Godot. Estilo anime/Ghibli (cel shading, água desenhada). Não afirmar testes que não foram feitos.
- Android NÃO foi compilado nem testado em aparelho (sem NDK/dispositivo no ambiente de desenvolvimento).

## Arquitetura (fonte única de verdade = grade de alturas 641x641, células de 2 m)
- `World::height()` (função exata) = `baseHeight` + `WaterBodies::carve` + plataformas das casas → grade → malha do terreno, textura de altura da água, scatter, jogador e câmera usam `terrainHeight/groundHeight` (mesma triangulação da malha).
- Renderer: céu → terreno (LOD 150/320 m, saias) → vegetação/casas (instancing por categoria×variante×célula 48 m, culling) → jogador → água (blend, sem depth write) → sombra.
- Módulos: SkyRenderer, TerrainRenderer, VegetationRenderer, WaterRenderer, Scatter, WaterBodies. Shaders em `game/shaders/Shaders.cpp`.
- Qualidade: `Quality.h` (Baixa/Média/Alta). Atualmente `GameScene::init` usa Média (sem botão no HUD ainda).
- Assets: `assets::` (`core/Assets.*`) lê do APK (AAssetManager) ou de pasta no PC. Céu: `android/app/src/main/assets/skybox/anime_day_cloudy_top.png`.

## Decisões
- Mapa 1280 m. Casas: vão de porta aberto (sem folha), piso, telhado fechado; colisores de parede com vão; step-up de até 0,55 m só em piso de casa.
- Pedrinhas (rocha variante 4) não têm colisor (atravessáveis por design). Vitória-régia flutua na água de propósito.
- Spawn na área de demonstração (margem leste do lago 0).

- Casas aumentadas (v0.3.1): 11,6x9,6 m, 14x11,2 m e 10,4x8,8 m (antes ~7x6 m); 44 casas no mapa. Variante 3 = CASA EM L (referencia enviada pelo usuario: duas alas, teto plano com mureta, quartinho no telhado, paredes turquesa embaixo/laranja em cima, 2 portas abertas, janelas vazadas); geometria compartilhada modelo+colisao em `lhouse::` (HouseSpec.h); ~45% das casas. Objetos da vitrine da demo nao nascem mais dentro de casas.

## Testes
`tools/pc_harness/build_and_run.sh` (Mesa llvmpipe): ver README. Última rodada: lógica 100% ok; GL sem erros; ~410–580 draw calls (Baixa→Alta) na cena de demo.

## Pendências / ideias
- Casa em L: cores podem ser refinadas; telhado sem guarda-corpo nas laterais da escada.
- Compilar e medir FPS/memória no Android; reduzir draw calls (agrupar células maiores / LOD de lotes) se preciso.
- Botão de qualidade no HUD; copas com folhas também na parte de baixo (vista de baixo mostra o miolo liso); colisor de troncos caídos para o jogador só em teste lógico básico.
- Reflexo real do ambiente na água (apenas céu estilizado hoje); espuma em volta das pedras na água.

- Plataformas de casas vizinhas agora se misturam com peso w^8 (a mais proxima domina); espacamento entre casas = canto + 3,2 m.
- Casa em L (v0.3.2): escada externa de concreto (12 degraus) no lado direito da ala dos fundos leva ao telhado andavel; mureta com abertura no patamar; quartinho do telhado enteravel. `World::groundHeight(x,z,y)` agora recebe a altura dos pes (o telhado so conta como chao se y > piso+2,4 m). Colisores das paredes da L terminam em 3,40 m; mureta e quartinho tem colisor proprio.
- Bug corrigido: `World::isFree` so olhava +-1 celula (10 m) e casas (raio ~13 m) se sobrepunham (16 de 41 casas). Agora a busca cobre r+16 m. Resultado: 39 casas, 0 sobrepostas (teste [7]); aldeias com raio 10-46 m.
