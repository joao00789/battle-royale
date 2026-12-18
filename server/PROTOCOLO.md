# Protocolo RUFIRE (UDP, little-endian)

Todo pacote: `'R' 'F' versao(u8=2) tipo(u8) token(u32)` + corpo. `token` = 0 no HELLO; depois e o token recebido no WELCOME
(descarta pacotes de quem nao e o dono do endereco). Tamanho maximo 160 bytes.

## Cliente -> servidor
| tipo | nome | corpo |
|---|---|---|
| 1 | HELLO | nomeLen u8, nome utf8 (<=16), guestLen u8, guestId (conta), modo u8 (0 BR, 1 CS) |
| 2 | STATE | seq u16, x f32, y f32, z f32, yaw f32, flags u8, speed u8 (m/s*10), vy i8 (m/s*8), arma i8 |
| 3 | HIT | alvo u8, dano u16, cabeca u8, arma u8 (relatado pelo atirador; o servidor valida) |
| 4 | PING | t u32 |
| 5 | BYE | - |
| 6 | RESPAWN | - |
| 7 | HEAL | vida u8 |
| 8 | SHOT | arma u8, ox,oy,oz f32, ex,ey,ez f32 (so efeito visual para os outros) |

flags (STATE): bit0 agachado, bit1 deitado, bit2 nadando, bit3 mirando/atirando, bit4 no chao, bit5 correndo.

## Servidor -> cliente
| tipo | nome | corpo |
|---|---|---|
| 101 | WELCOME | seu id u8, token u32 (no cabecalho ja vai o token), maxJogadores u8, seed u32 |
| 102 | SNAPSHOT | tick u16, n u8, n x {id u8, flags u8 (bit7 vivo), vida u8, abates u8, x,y,z,yaw f32, speed u8, vy i8, arma i8} |
| 103 | ROSTER | n u8, n x {id u8, nomeLen u8, nome} (a cada 2 s e ao entrar/sair) |
| 104 | DAMAGE | evId u16, atacante u8, dano u16, vidaNova u8, cabeca u8 |
| 105 | KILL | evId u16, matador u8, vitima u8, cabeca u8, arma u8 |
| 106 | PONG | t u32 (eco) |
| 107 | REJECT | motivo u8 (1 sala cheia, 2 versao) |
| 108 | SHOT_FX | atirador u8, arma u8, ox,oy,oz f32, ex,ey,ez f32 |
| 109 | ZONE | cx,cz,r f32, alvoX,alvoZ,alvoR f32, fase u8, estado u8 (0 espera, 1 encolhe, 2 fim), timer u16 s, dps u8 (sala BR, 1x/s) |
| 110 | KICK | motivoLen u8, motivo utf8 (anti-cheat/ban) |

Salas: BR (modo 0, zona segura autoritativa, sem renascer) e CS (modo 1, mata-mata, renasce).
Anti-cheat no servidor: velocidade/teleporte, voo, fora do mapa, cadencia, dano, alcance,
angulo de mira, cura impossivel e flood geram strikes; 6 strikes = kick + ban de 10 min
por guestId e IP (bans.json). Suspeitos sao registrados em suspects.log.

Eventos (DAMAGE/KILL) sao enviados 2x; o cliente descarta repetidos pelo `evId`.
O servidor e a autoridade da vida; a posicao vem do cliente (v1: o servidor so confere ritmo de tiro, alcance e dano maximo).
