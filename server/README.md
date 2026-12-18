# Servidor RUFIRE (v2) — pequeno e grátis

Servidor de partida online do RUFIRE. É **um único arquivo Node.js** (`server.js`), sem dependências, usando **UDP**.
Aguenta até 10 jogadores por sala (opção `--max`): sala **BR** (zona segura que encolhe,
sem renascer) e sala **CS** (mata-mata ranqueado, renasce). Inclui **anti-cheat no servidor**
(velocidade/teleporte, cadência, dano, alcance, ângulo de mira, cura, flood) com kick e ban
temporário por conta/IP (`bans.json`, registro em `suspects.log`). Protocolo em `PROTOCOLO.md`.
Contas (convidado/Google) ficam no Supabase: ver `docs/supabase.sql` na raiz do repo.

## Rodar (qualquer lugar com Node 16+)

```bash
cd server
node server.js --port 7777 --log        # --max 10 (padrão), --stats mostra uso a cada 10 s
```

Testado aqui: servidor Node 22 em loopback com o jogo (harness PC) e com 4 clientes de teste.
**Não testado:** internet de verdade, hospedagem gratuita, celular Android real.

## Opção 0 — testar de graça agora (sem hospedar nada)

| Onde | Como | Endereço no jogo |
|---|---|---|
| No próprio celular (Termux) | `pkg install nodejs`, copie a pasta `server`, `node server.js --log` | `127.0.0.1 7777` (padrão) |
| PC ou celular na mesma rede Wi‑Fi | rode o servidor no PC; descubra o IP (`ipconfig`/`ip a`); libere UDP 7777 no firewall | `192.168.x.x 7777` |

## Opção 1 — servidor público grátis (recomendado: Oracle Cloud "Always Free")

Servidor de jogo precisa de **UDP**. A maioria dos planos grátis (Render, Glitch, Vercel, Replit…) só aceita HTTP e **não funciona**.
A Oracle oferece uma VM pequena grátis para sempre (precisa de cartão para cadastro; não cobra no Always Free) e libera UDP:

1. Crie conta em oracle.com/cloud/free e crie uma instância "Always Free" (Ubuntu, forma `VM.Standard.E2.1.Micro` ou Ampere A1).
2. Na VCN da instância → *Security List* → **Ingress Rule**: origem `0.0.0.0/0`, protocolo **UDP**, porta destino **7777**.
3. Na VM: abrir o firewall do Ubuntu
   `sudo iptables -I INPUT -p udp --dport 7777 -j ACCEPT && sudo netfilter-persistent save`
4. Instalar e rodar:
   ```bash
   sudo apt update && sudo apt install -y nodejs
   # copie a pasta server/ para a VM (scp) e então:
   node server.js --port 7777 --log
   ```
   Para deixar rodando sempre: `sudo npm i -g pm2 && pm2 start server.js -- --port 7777 && pm2 save && pm2 startup`
   (ou Docker: `docker build -t rufire-server . && docker run -d --restart=always -p 7777:7777/udp rufire-server`).
5. Anote o **IP público** da VM.

Alternativa: Fly.io (suporta UDP com IP dedicado, mas o plano grátis é limitado e pode pedir cartão) usando o `Dockerfile` desta pasta.

## Apontar o jogo para o servidor

O jogo lê o arquivo **`server.txt`** na pasta de dados do app (`host porta` numa linha, ex.: `203.0.113.10 7777`).
Se não existir, usa `kDefaultHost`/`kDefaultPort` em `game/net/NetConfig.h` (padrão `127.0.0.1 7777`).
**Para distribuir o APK já apontando para o seu servidor, troque `kDefaultHost` pelo IP público e recompile.**
(No lobby, o cartão de modo alterna até **ONLINE**; JOGAR conecta.)

## O que o servidor faz (v1) e limites

- Sala única pública, até 10 jogadores, todos nascem no chão (sem avião/paraquedas online ainda).
- Servidor é dono da **vida**: valida taxa de tiro, dano máximo por arma, alcance, token, 90 pacotes/s e timeout de 8 s; renascer só ≥ 2,5 s após morrer.
- **Posições e acertos vêm do cliente** (o servidor não checa paredes nem a posição real): dá para trapacear. Serve para testar com amigos, não para ranqueado.
- Sem criptografia, sem contas, sem matchmaking/amigos; loot e itens do chão não são sincronizados.
- Uso estimado: ~ 15 snapshots/s × 10 jogadores ≈ poucos KB/s por cliente — cabe folgado na VM grátis.
