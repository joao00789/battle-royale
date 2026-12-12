# Battle Royale 3D — Motor próprio

Jogo Battle Royale 3D para Android em C++17 + OpenGL ES 3.0, **sem game engine**. O APK sai pelo GitHub Actions.

## Status (versão 0.3 — visual anime, mapa grande, casas enterráveis)
**Ainda não foi compilado com o NDK nem testado em celular** (veja "Testes").

### O que mudou na 0.3
- **Céu**: textura `anime-day-cloudy` (assets/sky_anime_day.png). A cor da névoa é lida da própria textura, então o horizonte do mar/terreno some no céu sem linha dura. Se a textura não carregar, usa o céu procedural antigo.
- **Estilo anime**: sombreamento em 3 tons (sombra azul-violeta, tom base, luz quente) com borda suave e cores mais vivas.
- **Folhas**: cada copa tem um núcleo sólido (acabou o "vazado", não se vê o céu através da árvore) e folhas pintadas em 3 tons chapados (sombra verde-azulada / verde / luz amarelo-limão). Cerejeira rosa mantida. Árvores distantes usam um modelo simples (LOD).
- **Pedras**: o colisor agora segue o formato real de cada pedra (vários círculos nas pedras alongadas e nos grupos). Colisão roda todo frame, não só andando.
- **Casas**: ocas, **sem porta** (só um vão com moldura), piso de madeira, empenas fechadas (corrige o telhado vazado), caixas e suporte com armas por dentro. O chão sob cada casa é aplainado. Colisão: 4 paredes com o vão livre. A câmera não fica do lado de fora da parede nem dentro da copa das árvores.
- **Mapa**: 1280 m x 1280 m (antes 640 m). 9 vilas (antes 4), ~70 casas, floresta, troncos caídos, samambaias, cogumelos. Mar infinito até o horizonte.
- **Água estilo desenho**: faixas de cor por profundidade, linhas de onda, brilhos, reflexo do céu, espuma em anéis. O bug da praia foi corrigido: a malha da água na costa usa a mesma grade do terreno, e a espuma é medida em metros até a linha d'água.
- **Qualidade**: `Renderer::setQuality(Quality::Low|Medium|High)` (padrão Média) reduz distância de desenho e detalhes da água. Ainda **não há botão** na tela.

### Pendências conhecidas
- Pontos de loot existem em `World::lootSpots()` (dentro das casas), mas **coletar armas/equipamentos ainda não está implementado**.
- Não há contorno (outline) estilo anime; janelas são decoração (sem buraco na parede); a câmera dentro da casa fica bem perto do jogador.
- Rios e lagos separados, ondas altas no mar e vento por região da missão original ainda não existem.
- Desempenho no celular não medido. A partida gera o mundo no início (≈0,3 s + 0,9 s no PC; no celular será mais lento).

## Painel debug (editor de mapa dentro do jogo)
Botao **DEBUG** no canto superior direito. Abre o painel com:
- **Relevo**: SUBIR, BAIXAR, MONTANHA (1 toque), APLANAR (vai para a ALTURA escolhida), SUAVIZAR
- **Cor do chao**: GRAMA, AREIA, ROCHA, TRILHA, SEM COR (volta ao automatico)
- **MODO: PINTAR / MOVER**: em PINTAR, tocar/arrastar no mundo aplica a ferramenta onde o dedo encosta no terreno (o analogico do canto esquerdo continua funcionando). Em MOVER, os controles do jogo voltam ao normal.
- **RAIO / FORCA / ALTURA** com botoes `-` e `+`; **ZOOM +/-** (segurar) afasta a camera e inclina para ver o mapa de cima; `<` `>` (segurar) giram a camera
- **DESFAZER**, **LIMPAR** (toque duas vezes), **SALVAR** e **ENVIAR**
- **SALVAR** grava `mapa-alteracoes.txt` em `Android/data/com.battleroyale.game/files/` (o caminho aparece no painel) e o jogo **le esse arquivo ao abrir**, refazendo as alteracoes. **ENVIAR** abre o menu de compartilhar do Android com o mesmo texto (salvar em Arquivos, WhatsApp, colar na IA...). Para voltar ao mapa original: LIMPAR + SALVAR.
- O .txt lista cada alteracao numerada (ferramenta, raio, intensidade, altura e todos os pontos x,z) e traz no cabecalho as regras de calculo, para uma IA conseguir reproduzir o mapa.
- **VOAR** (coluna da esquerda do painel): liga o voo livre (sem gravidade nem colisao); **SOBE** / **DESCE** (segurar) mudam a altura e o botao de pulo tambem sobe. **VEL -/+** muda a velocidade (0,5x a 10x) de andar, correr e voar.
- Limite: casas, arvores e pedras **nao** sobem/descem junto durante a edicao; so aparecem na nova altura quando o jogo e reaberto com o .txt salvo (o mundo e gerado depois de ler o arquivo).
- Codigo: `game/world/MapEdit.*` (alteracoes, salvar/ler .txt), `game/debug/DebugPanel.*` (painel e toque), `UiRenderer::rect/text` (retangulos e fonte 5x7).

## Controles
- Esquerda da tela: analógico · Direita: girar câmera · Botão grande: pular · Botão pequeno: correr (liga/desliga)

## Compilar
Suba ao GitHub, aba Actions, baixe o artifact `battle-royale-debug-apk`. O job `desktop-test` (opcional) roda os testes de lógica e gera capturas (`capturas-de-tela`).

## Testes (no PC)
```
tools/offscreen/logic.sh          # colisão com pedras, entrar nas casas, paredes, piso plano, câmera (sem GPU)
tools/offscreen/build.sh          # renderiza com o Renderer real via Mesa (GLES 3.2) e salva capturas .ppm
```
Resultado desta versão: **logic.sh passou** (201 pedras: 0 invasões; 71 casas: todas enterráveis, 0 paredes atravessadas, 0 pisos desnivelados) e os shaders compilaram sem erro no Mesa. **Não verificado**: compilação com NDK real, shaders em GPU de celular (Mali/Adreno), FPS e memória no aparelho.

## Estrutura
- `engine/` — math, renderer (Shader, Mesh, Texture, Renderer, UiRenderer), input, platform (EGL, Assets, main Android), third_party (stb_image)
- `game/` — world (ilha, terreno, água), assets (modelos procedurais), player, camera, scenes
- `android/` — projeto Gradle; `android/app/src/main/assets/sky_anime_day.png` é o céu
- `tools/offscreen/` — testes no PC
