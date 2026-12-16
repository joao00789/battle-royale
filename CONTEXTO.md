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
- v0.4 NADO: `Player::swimming()`. Entra em agua com mais de 1,15 m (mar, lagos, rios), pes a 1,25 m abaixo da superficie (cabeca fora), boia levemente, velocidade 2,8 (4,2 correndo), sem pulo; sai com histerese (<0,95 m) e sobe a margem suavemente (ate 1 m acima da agua). Limite do mar nadavel = borda do mundo - 12 m. Camera nao entra na agua. Sem sombra no fundo quando nada. Vadeando (>0,45 m) = 75% da velocidade.
- v0.4 ESPUMA: ruido estatico + limiares alargados com fwidth(depth), fase do anel so por tempo global (sem step duro); agua 0,03 m acima + polygon offset (sem z-fighting com a areia). Medido no PC: variacao entre quadros consecutivos na praia = 0,004% dos pixels com diff>25.

## v0.5 (2026-12-14) — arvores GLB, vento, folhas, personagem animado, HUD Free Fire, aviao, armas
- ARVORES DO USUARIO (GLB): `tools/asset_pipeline/convert_trees.py` converte `arvore_{redonda,pinheiro,rosa,salgueiro}.glb` (Tronco+Folhas, cor por vertice, sem normais) para `assets/models/tree_*.brm` (BRM1: pos f32, normal i8, sway u8, cor u8; indices u16). Normais calculadas (folha = mistura bola da copa 70% + normal da face 30%), peso de vento por vertice e 3 LODs (LOD1 34% das folhas x1.40, LOD2 11% x2.05). `game/assets/BrmModels.*` carrega; sem o arquivo cai na arvore procedural. kTree agora tem 4 variantes (0 redonda, 1 pinheiro, 2 rosa, 3 salgueiro perto da agua; acima de 16 m so pinheiro). LOD no VegetationRenderer: `treeLodDist` e 2.4x.
- VENTO: balanco por objeto (ja existia) com pesos maiores nas pontas da copa + tremulo por vertice no `kPropVS`.
- FOLHAS CAINDO: `game/vegetation/LeafParticles.*` pool CPU (30/70/150 por qualidade) nascendo nas copas das arvores a <42 m da camera (nao pinheiro), vento + balanco + giro, quad com forma de folha (alpha test), cor por especie (redonda: vermelho/laranja/amarelo; rosa: petalas; salgueiro: verde claro).
- PERSONAGEM (`player.glb`, T-pose sem esqueleto): `convert_player.py` cria esqueleto de 17 ossos + pesos por distancia a capsulas -> `models/player.brp` (BRP1, 32 B/vertice) + `player_base.jpg` 1024. Skinning na GPU (`kSkinVS`, 17 matrizes). `game/character/Animator.*`: animacao 100% procedural com suavizacao exponencial entre poses; IK de 2 ossos nos bracos quando armado. Estados: parado, andar, correr, agachar, andar agachado, pular, cair, nadar (crawl), boiar, mirar, atirar (recuo), recarregar, morrer, queda livre, paraquedas, sentado no aviao, acenar, dancar, reacao a dano. Modelo 1.8 m, frente +z. Fuzil procedural na mao (`makeRifleMesh`).
- HUD (estilo Free Fire): `engine/input/TouchControls.*` (botoes, edicao) + `game/hud/Hud.*` (desenho) + `UiRenderer` (rrect, texto com fonte `ui_font.png` DejaVu Bold + `hud/FontMetrics.h`). Analogico flutuante (empurrar ao maximo = correr), tiro grande + tiro 2, pulo, agachar, recarregar, mira, pegar, curar, 2 slots de arma, vida/colete, municao, minimapa, bussola, avisos, FPS. BOTAO DE TIRO MOVEL: botao "HUD" (canto superior direito) abre o modo de edicao: arrastar qualquer botao, selecionar + `-`/`+` muda o tamanho, Restaurar, Salvar (grava `hud_layout.txt` em `internalDataPath`). Arrastar o dedo sobre o botao de tiro tambem gira a camera.
- AVIAO (`aviao.glb`): `convert_plane.py` -> `models/plane.brm` (corpo + 4 helices que giram). Fluxo em `game/gameplay/Match.*`: aviao cruza a ilha a 150 m / 42 m/s -> PULAR -> queda livre (steer) -> paraquedas (abre ao tocar PULAR ou sozinho <80 m) -> pouso -> jogo.
- ARMAS/ITENS: Pistola, Fuzil, Submetralhadora; municao/recarga (2 s); tiro por raio (terreno, arvores, pedras, paredes) com traco; 3 itens por casa (armas, municao, kit medico, colete) pegos pelo botao PEGAR. Comeca com pistola. NAO HA inimigos/bots/rede (abates e vivos sao so contadores).
- Testes novos: [9] voo, [10] itens, [11] tiro/recarga, [12] animacao. Harness: `POSES=1` (folha de poses), `HUD=1` (capturas do HUD).
- Android (NDK) e FPS em aparelho NAO testados.

## v0.5.1 (2026-12-14) — agachar / deitar / pulo refeitos
- Agachar: coxa 66 graus, joelho ~95 graus, quadril baixo e para tras, tronco inclinado e cabeca erguida (pes sob o quadril). Deitar (de bruços): corpo horizontal, maos a frente (IK), rasteja alternando bracos/pernas; armado: arma a frente da cabeca, cano nivelado.
- Nova postura em `Match` (`stance` 0 em pe/1 agachado/2 deitado): a troca passa por todos os niveis (0,3 s cada) e o Animator mistura mais devagar (transicao visivel). Botao DEITAR no HUD (`kBtnProne`, movel como os outros). Pular de agachado/deitado levanta primeiro. Velocidade: agachado 55%, deitado 25%.
- Pulo: decolagem -> subida (joelhos recolhidos, bracos a frente) -> descida (pernas esticam, bracos abertos) -> amortecimento no pouso proporcional a velocidade da queda.
- Bug corrigido: `Pose::useIk` nao era zerado entre animacoes (maos presas na cabeca depois de deitar).

## v0.5.2 (2026-12-14) — camera por cima do ombro + otimizacao
- CAMERA (`game/camera/OrbitCamera.*`): por cima do ombro direito (deslocamento 0,55 m; 0,70 m ao mirar), distancia 3,3 m (2,5 mirando; antes 6,5 m centralizada), altura do pivo conforme a postura (em pe 1,55 / agachado 1,05 / deitado 0,55 / nado 1,3). Colisao: varredura pivo->camera contra as caixas das paredes (a camera encosta e chega mais perto, volta suave), ombro recua se encosta na parede, DENTRO DA CASA o teto limita a altura da camera (`ceilingAt`, usa a planta real da casa em L). Mira = centro da tela (raio paralelo ao eixo da camera). Teste [13]: 24 casas x 8 direcoes, camera sempre dentro da casa e abaixo do forro.
- OTIMIZACAO: arvores GLB agora com 4 LODs (100% / 26% x1.5 / 9% x2.1 / 2.5% x3.4 das folhas; distancias = 0.26x, 1.1x, 2.2x de `treeLodDist`); arvores nao sao desenhadas alem de 92% da neblina; qualidade menor tambem reduz a quantidade de arvores (Baixa 72%, Media 87%); texto do HUD em UM draw call (antes 1 por letra); qualidade adaptativa (FPS < 30 por 4 s => cai um nivel, nunca sobe sozinha). Triangulos de vegetacao na cena de demo (Baixa/Media/Alta): 1,14M/1,67M/2,2M -> 0,39M/0,60M/0,90M. Tempo do quadro no PC por software (so comparativo): 84/119/169 ms -> 52/72/95 ms.
- Harness: `CAM=1` (capturas da camera dentro/fora de casa); imprime triangulos por categoria.
- Ajuste (23:25): camera mais perto ainda — 2,3 m (1,7 mirando), ombro 0,50/0,62 m, FOV 0,90 rad (0,80 mirando; 1,0 fora do chao). `OrbitCamera::setFov`.

## v0.6 (2026-12-15) — bots, dano por regiao, miras, sensibilidade 0-200, mira assistida
- BOTS (`game/gameplay/Match.*`, sem GL): `Match::spawnBots` (6 bots, criados ao pousar; os 2 primeiros nascem a 28-45 m). Cada `Bot` tem `Player body` (mesma fisica/colisao do jogador), `Animator` proprio e arma (fuzil/SMG). IA: passeia entre pontos validos (nao agua), percebe o jogador (linha de visada a cada ~0,15 s, cone frontal + 30 m em volta + alerta ao ser atingido), combate (anda, recua, anda de lado, agacha), atira em rajadas de 3-7 tiros (cadencia = 40% da arma, pausa 0,5-1,4 s, recarrega 2 s) com erro de pontaria `0,03 + 0,0008*dist` rad; dano ao jogador = dano da arma x `botDamageScale` (0,22; cabeca x1,7). Morrem, soltam a arma + municao (loot) e renascem em 7 s a 45-85 m (`botRespawn`). `botsFrozen` = bots parados (harness).
- Jogador morto: botao PULAR vira RENASCER (apos 1,2 s) -> `respawnPlayer` (ponto aleatorio longe dos bots).
- DANO POR REGIAO: cabeca = esfera r 0,17 m em y 1,66 (1,20 agachado), corpo = cilindro r 0,32 m. Cabeca x2 (AWM x2,5, pistola/SMG x1,8). Numero de dano: VERMELHO = cabeca, AMARELO = corpo (`DamagePop` -> `HudPop`, projetado em GameScene::render). Marcador de acerto em X (branco corpo / vermelho cabeca ou abate), vinheta + setas vermelhas de onde veio o tiro (`hurtHeading`), nome e barra de vida acima dos bots.
- ARMAS: nova AWM (`kAwm`, 5 tiros, dano 95, 0,9 tiros/s, 420 m; 2 no corpo/1 na cabeca). `ItemType` ganhou `kItemAwm` (mesma ordem de `WeaponId`). `Match::init(world, testLoadout=true)`: comeca com Fuzil + AWM + 150 de municao (para testar); `false` = so a pistola (regra original).
- MIRAS: `ScopeType` (ponto vermelho 1,35x, 2x, 4x, AWM 8x; `kScopeMag`). Botao MIRA liga/desliga; botao novo "PV/2x/4x" (`kBtnScopeSel`) troca a mira do fuzil/SMG/pistola; a AWM usa sempre a luneta 8x. 2x/4x/AWM = visao pela luneta em 1a pessoa (camera no olho, corpo escondido, overlay circular com reticula e mil-dots em Hud.cpp); ponto vermelho continua em 3a pessoa com o ponto vermelho. FOV = 2*atan(tan(0,45)/zoom). Imprecisao: com luneta x0,35; AWM sem luneta x8.
- SENSIBILIDADE 0-200 (`engine/input/Settings.*`, `GameSettings`): Geral, Ponto vermelho, 2x, 4x, AWM, Olhadinha (+ Mira assistida 0-100). Padrao 100/100/90/80/70/100, assistida 70. Tela de ajustes = botao "SENS" (topo direito); barras arrastaveis + botoes -/+ (passo 5); "Restaurar"/"Salvar e fechar"; grava `settings.txt` na pasta gravavel; jogo pausa enquanto aberta. Em GameScene: giro = pixel/dp * 0,0075 * (sens/100), e com luneta multiplica por tan(fov/2)/tan(0,45) (mesmo movimento do dedo = mesmo movimento na tela).
- OLHADINHA (botao `kBtnPeek`, icone de olho): segurando, a camera gira livre em volta do personagem (usa a sensibilidade "Olhadinha"), o corpo/andar continuam no yaw de antes; ao soltar a camera volta suave. Arrastar o dedo no botao tambem gira.
- MIRA ASSISTIDA (`Match::computeAssist`): com o tiro apertado e um bot vivo/visivel dentro de um cone (angulo ~atan(1,6 m/dist), 1,7..10 graus, menor com zoom), puxa a mira ao PEITO: taxa 16/s x forca (x2,2 nos primeiros 0,18 s = o "puxaozinho"); o tiro ja sai na direcao puxada. NAO puxa se a mira ja esta na cabeca (deixa o headshot) nem se ja esta em cima do peito; em GameScene o puxao cai para 35% se o jogador arrasta a camera rapido (>700 dp/s). `GameSettings::aimAssist` 0 desliga.
- PERFORMANCE: `World::nearCircles/nearBoxes` (grade de colisores 16 m) usada por `raycastWorld` e `Player::resolveCollisions` (antes varria todos os colisores a cada passo do raio). Medido: Match.update com 6 bots ~0,02 ms/quadro no PC.
- Renderer: `SceneExtras::bots` (cada bot com seu `Animator*` + tint; `CharacterRenderer::draw(anim,...,tint)`; sombra por bot). Shader de pele ganhou `uTint`. Texto da UI recorta 1,5 texel por celula (vazamento do atlas em letras pequenas).
- Harness: `SCENE=1` (GameScene completa: `sc_bots/sc_reddot/sc_2x/sc_4x/sc_awm/sc_settings.png`); testes [14]-[17] (zonas de acerto, mira assistida, IA dos bots, ajustes/persistencia). scenes/ agora entra no build do harness.
- NAO TESTADO: build Android (NDK), FPS/memoria no aparelho, toque real (sliders, olhadinha, botao de trocar mira). Bots nao tem som, nao sobem escadas de proposito, nao usam kit medico, sem strafe-animacao (andam de lado com a animacao de frente). Dificuldade ajustavel em `Match::botDamageScale` e na formula `sigma` de `botShoot`.

## v0.7 (2026-12-16) — LOBBY, mira assistida automatica, camera mais longe
- **Camera**: distancia normal 3.4 m, mirando 2.4 m, ponto vermelho 2.1 m, FOV 0.95 (0.85 mirando). Colisao de parede continua aproximando dentro das casas.
- **Mira assistida NAO e mais ajustavel** (slider/`aimAssist` removidos de `Settings`; chave antiga "assist" ignorada). Regra: `Match::findAssistTarget` acha inimigo perto da mira -> `crosshairRed=true` (mira fica vermelha no HUD) -> ao apertar atirar, `computeAssist` puxa a mira para o PEITO (forca fixa `aimAssist=0.85`). Sem puxao se ja estiver na cabeca/no peito.
- **Lobby** (`game/lobby/Lobby.*`, `Profile.*`): fundo `lobby_bg.jpg` (imagem 2 do usuario, "cover"), personagem 3D (modelo do jogador, animacao idle, emotes) renderizado sobre a plataforma via `Renderer::beginLobbyFrame/drawLobbyCharacter`, UI com escala `u=H/941` a partir das coordenadas da imagem de referencia 1672x941 (ancoras esq./dir.). Botoes: perfil/moedas/diamantes, 5 icones topo direito, banner Evento de Natal, LOJA/PASSE/MISSOES/EVENTOS, chat, barra COFRE|ARMAS|PERSONAGEM|LAB, cartao de modo (toque troca: BR RANQUEADO 6 bots / TREINO LIVRE 3 / COMBATE TOTAL 10), presente, JOGAR.
- **Abas funcionais**: PERFIL (nivel/XP, partidas, abates, mortes, tiros na cabeca, K/D, moedas), ARMAS (escolhe arma 1 e 2 do inicio da partida; stats em barras), COFRE (grade de 12 slots, 6 desbloqueados), PERSONAGEM (Acenar/Dancar/Parar; arrastar na tela gira o boneco), MISSOES (progresso de abates/cabecas/partidas, sem resgatar premio). "Em breve": Loja, Passe, Eventos, Lab, Amigos, Presentes, Calendario.
- **Perfil** persistido em `profile.txt` (nome, xp, moedas, diamantes, estatisticas, armas, modo). +10 xp/moeda por abate (+15 cabeca), +25 por partida.
- **Fluxo**: `GameScene::inLobby_` (comeca no lobby). JOGAR -> `startMatch()` (`Match::initWithLoadout`). Morrer -> botao LOBBY (ou Ajustes -> "Sair da partida") -> `leaveMatch()`.
- **Entrada**: `TouchControls` modo lobby (`setLobbyMode`, `takeTap`, `takeLobbyDrag`), `kBtnLobby`, `takeLeaveRequest`. Painel de ajustes (`Hud::drawSettingsPanel`) tambem abre no lobby (engrenagem).
- **UiRenderer**: `loadLobbyAssets`, `image()`, `icon()` (atlas `ui_icons.png` 8x3 gerado por `tools/asset_pipeline/make_ui_icons.py`), `Texture::loadImageRGBA`.
- **Testes** ([18]): mira vermelha, perfil/persistencia, loadout do lobby, toque x arrasto, "Sair da partida". Harness `SCENE=1` gera `lb_*.png` (lobby/abas) e `sc_*.png`.
- **NAO testado**: build Android (NDK), FPS/memoria no aparelho, toque real. Verificado so por Mesa llvmpipe no PC.
- **Pendencias**: lojas/passe/eventos/lab/amigos sao placeholders; resgatar missoes; multiplayer; animacao de strafe.
