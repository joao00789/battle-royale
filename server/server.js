#!/usr/bin/env node
// Servidor RUFIRE v2 (UDP). Duas salas: BR (zona segura, sem renascer) e CS (mata-mata, renasce).
// Anti-cheat no servidor: velocidade/teleporte, cadencia, dano, alcance, angulo de mira,
// posicao fora do mapa, cura abusiva, flood de pacotes. Strikes -> kick -> ban temporario
// por guestId + IP (persistido em bans.json ao lado do servidor). Suspeitos em suspects.log.
// Uso: node server.js [--port 7777] [--max 10] [--log]
'use strict';
const dgram = require('dgram');
const fs = require('fs');
const path = require('path');

const args = process.argv.slice(2);
const opt = (n, d) => { const i = args.indexOf('--' + n); return i >= 0 && args[i + 1] ? args[i + 1] : d; };
const PORT = parseInt(opt('port', process.env.PORT || '7777'), 10);
const MAX_PLAYERS = parseInt(opt('max', '10'), 10);
const VERBOSE = args.includes('--log');
const VERSION = 2, SEED = 20261212;
const TICK_MS = 66, TIMEOUT_MS = 8000, ROSTER_MS = 2000, RESPAWN_MIN_MS = 3000, MAX_PKT = 220;
const MAP_HALF = 640;                 // mapa 1280x1280 centrado em 0,0
const MAX_SPEED = 15;                 // m/s horizontal (corrida ~8; margem p/ rede)
const MAX_VY = 60;                    // m/s vertical (queda livre)
const STRIKE_KICK = 6, BAN_MS = 10 * 60 * 1000;
// mesma tabela de armas do jogo: [dano, tiros/s, alcance (m), multiplicador de cabeca]
const WEAPONS = [[24, 4.5, 120, 1.8], [28, 9, 220, 2.0], [19, 13, 150, 1.8], [95, 0.9, 420, 2.5]];
// fases da zona BR: raio alvo, espera (s), encolhendo (s), dano/s fora (igual ao cliente)
const ZONE_PHASES = [[420,45,35,1],[300,40,30,2],[205,35,28,3],[140,32,25,5],[90,30,22,8],[55,28,20,12],[30,25,18,18],[12,22,15,25]];

const T = { HELLO: 1, STATE: 2, HIT: 3, PING: 4, BYE: 5, RESPAWN: 6, HEAL: 7, SHOT: 8,
            WELCOME: 101, SNAPSHOT: 102, ROSTER: 103, DAMAGE: 104, KILL: 105, PONG: 106, REJECT: 107, SHOT_FX: 108, ZONE: 109, KICK: 110 };

const sock = dgram.createSocket({ type: 'udp4', reuseAddr: true });
const players = new Map();      // "ip:porta" -> jogador
const ids = new Array(256).fill(null);
let tick = 0, evCounter = 0;
const log = (...a) => { if (VERBOSE) console.log(new Date().toISOString().slice(11, 19), ...a); };
const now = () => Date.now();

// ---- banimentos persistidos
const BAN_FILE = path.join(__dirname, 'bans.json');
let bans = {};   // guestId ou ip -> { until, reason }
try { bans = JSON.parse(fs.readFileSync(BAN_FILE, 'utf8')); } catch (e) { bans = {}; }
function saveBans() { try { fs.writeFileSync(BAN_FILE, JSON.stringify(bans)); } catch (e) { /* sem disco: ban so em memoria */ } }
function isBanned(key) { const b = bans[key]; return b && b.until > now(); }
function suspect(p, why) {
  const line = `${new Date().toISOString()} ${p.name} guest=${p.guestId || '-'} ip=${p.address} strikes=${p.strikes} ${why}\n`;
  console.log('[anti-cheat]', line.trim());
  try { fs.appendFileSync(path.join(__dirname, 'suspects.log'), line); } catch (e) {}
}
function strike(p, why, weight = 1) {
  p.strikes += weight;
  suspect(p, why);
  if (p.strikes >= STRIKE_KICK) kick(p, 'Removido pelo anti-cheat: ' + why, true);
}
function kick(p, reason, ban) {
  const body = Buffer.concat([Buffer.from([Math.min(80, Buffer.byteLength(reason))]), Buffer.from(reason.slice(0, 80), 'utf8')]);
  send(p, Buffer.concat([header(T.KICK, p.token, 0), body]));
  if (ban) {
    const until = now() + BAN_MS;
    if (p.guestId) bans[p.guestId] = { until, reason };
    bans[p.address] = { until, reason };
    saveBans();
  }
  removePlayer(p, 'kick: ' + reason);
}

// ---- zona segura por sala (BR)
function newZone() {
  return { cx: 0, cz: 0, r: 1280 * 0.62, tx: 0, tz: 0, tr: ZONE_PHASES[0][0],
           phase: 0, state: 0, endsAt: now() + ZONE_PHASES[0][1] * 1000, dps: ZONE_PHASES[0][3],
           fromX: 0, fromZ: 0, fromR: 1280 * 0.62, shrinkMs: 1 };
}
const zones = { 0: newZone(), 1: null };   // sala 0 = BR (zona), sala 1 = CS (sem zona)
function pickTarget(z) {
  const [tr] = ZONE_PHASES[z.phase];
  const maxOff = Math.max(0, z.r - tr) * 0.7;
  const a = Math.random() * Math.PI * 2, d = maxOff * Math.random();
  z.tx = z.cx + Math.sin(a) * d; z.tz = z.cz + Math.cos(a) * d; z.tr = tr;
}
pickTarget(zones[0]);
function updateZone() {
  const z = zones[0], t = now();
  const room = [...players.values()].filter(p => p.mode === 0);
  if (!room.length) { zones[0] = newZone(); pickTarget(zones[0]); return; }   // sala vazia: zona reseta
  if (z.state === 0 && t >= z.endsAt) {
    z.state = 1; z.fromX = z.cx; z.fromZ = z.cz; z.fromR = z.r;
    z.shrinkMs = ZONE_PHASES[z.phase][2] * 1000; z.endsAt = t + z.shrinkMs;
    log('zona encolhendo, fase', z.phase);
  } else if (z.state === 1) {
    const f = Math.min(1, 1 - (z.endsAt - t) / z.shrinkMs);
    z.cx = z.fromX + (z.tx - z.fromX) * f;
    z.cz = z.fromZ + (z.tz - z.fromZ) * f;
    z.r = z.fromR + (z.tr - z.fromR) * f;
    if (f >= 1) {
      z.cx = z.tx; z.cz = z.tz; z.r = z.tr; z.phase++;
      if (z.phase >= ZONE_PHASES.length) { z.state = 2; }
      else { z.state = 0; z.dps = ZONE_PHASES[z.phase][3]; z.endsAt = t + ZONE_PHASES[z.phase][1] * 1000; pickTarget(z); }
    }
  }
}
function zoneDamage() {
  const z = zones[0];
  for (const p of [...players.values()]) {
    if (p.mode !== 0 || !p.alive || !p.hasState) continue;
    if (Math.hypot(p.x - z.cx, p.z - z.cz) <= z.r) continue;
    p.health = Math.max(0, p.health - z.dps);
    const body = Buffer.alloc(7);
    body.writeUInt16LE((++evCounter) & 0xFFFF, 0); body[2] = 0; body.writeUInt16LE(z.dps, 3); body[5] = p.health; body[6] = 0;
    sendEvent(p, T.DAMAGE, body);
    if (p.health <= 0) {
      p.alive = false; p.diedAt = now(); p.deaths++;
      const k = Buffer.alloc(6); k.writeUInt16LE((++evCounter) & 0xFFFF, 0); k[2] = 0; k[3] = p.id;
      for (const q of players.values()) if (q.mode === 0) sendEvent(q, T.KILL, k);
      log('morreu fora da zona', p.name);
    }
  }
}
function sendZone(p) {
  const z = zones[0];
  const body = Buffer.alloc(29);
  body.writeFloatLE(z.cx, 0); body.writeFloatLE(z.cz, 4); body.writeFloatLE(z.r, 8);
  body.writeFloatLE(z.tx, 12); body.writeFloatLE(z.tz, 16); body.writeFloatLE(z.tr, 20);
  body[24] = z.phase; body[25] = z.state;
  body.writeUInt16LE(Math.max(0, Math.round((z.endsAt - now()) / 1000)), 26);
  body[28] = z.dps;
  send(p, Buffer.concat([header(T.ZONE, p.token, 0), body]));
}

function header(type, token, bodyLen) {
  const b = Buffer.alloc(8 + bodyLen);
  b[0] = 0x52; b[1] = 0x46; b[2] = VERSION; b[3] = type; b.writeUInt32LE(token >>> 0, 4);
  return b;
}
function send(p, buf) { sock.send(Buffer.from(buf), p.port, p.address); }
function sendTo(address, port, buf) { sock.send(Buffer.from(buf), port, address); }
function sameRoom(p) { return [...players.values()].filter(q => q.mode === p.mode); }

function newId() { for (let i = 1; i < 255; i++) if (!ids[i]) return i; return 0; }
function clampName(s) { return s.replace(/[^\p{L}\p{N} _.\-]/gu, '').slice(0, 16) || 'Jogador'; }
function clampGuest(s) { return s.replace(/[^A-Za-z0-9\-]/g, '').slice(0, 64); }

function sendRoster(target) {
  const list = target ? sameRoom(target) : [...players.values()];
  const parts = list.map(p => { const n = Buffer.from(p.name, 'utf8'); return Buffer.concat([Buffer.from([p.id, n.length]), n]); });
  const body = Buffer.concat([Buffer.from([list.length]), ...parts]);
  const out = Buffer.concat([header(T.ROSTER, 0, 0), body]);
  if (target) { out.writeUInt32LE(target.token >>> 0, 4); send(target, out); }
  else for (const p of players.values()) { out.writeUInt32LE(p.token >>> 0, 4); send(p, out); }
}
function sendEvent(p, type, bodyBuf) {
  const out = Buffer.concat([header(type, p.token, 0), bodyBuf]);
  send(p, out);
  setTimeout(() => { if (players.get(p.key) === p) send(p, out); }, 40);
}
function removePlayer(p, why) {
  if (!players.delete(p.key)) return;
  ids[p.id] = null;
  log('saiu', p.id, p.name, why);
  sendRoster(null);
}

function onHello(rinfo, buf) {
  const key = rinfo.address + ':' + rinfo.port;
  let p = players.get(key);
  if (!p) {
    if (buf[2] !== VERSION) { const r = header(T.REJECT, 0, 1); r[8] = 2; sendTo(rinfo.address, rinfo.port, r); return; }
    const nl = Math.min(buf[8] || 0, 16, Math.max(0, buf.length - 9));
    const name = clampName(buf.slice(9, 9 + nl).toString('utf8'));
    let o = 9 + nl, guestId = '', mode = 0;
    if (o < buf.length) { const gl = Math.min(buf[o], 64, buf.length - o - 1); guestId = clampGuest(buf.slice(o + 1, o + 1 + gl).toString('utf8')); o += 1 + gl; }
    if (o < buf.length) mode = buf[o] === 1 ? 1 : 0;
    if (isBanned(rinfo.address) || (guestId && isBanned(guestId))) {
      const reason = 'Conta banida temporariamente pelo anti-cheat';
      const body = Buffer.concat([Buffer.from([Buffer.byteLength(reason)]), Buffer.from(reason, 'utf8')]);
      sendTo(rinfo.address, rinfo.port, Buffer.concat([header(T.KICK, 0, 0), body]));
      log('banido tentou entrar', name, guestId, rinfo.address);
      return;
    }
    if ([...players.values()].filter(q => q.mode === mode).length >= MAX_PLAYERS) {
      const r = header(T.REJECT, 0, 1); r[8] = 1; sendTo(rinfo.address, rinfo.port, r); return;
    }
    const id = newId();
    if (!id) return;
    p = { key, address: rinfo.address, port: rinfo.port, id, name, guestId, mode,
          token: (Math.random() * 0xFFFFFFFF) >>> 0 || 1,
          x: 0, y: 0, z: 0, yaw: 0, flags: 16, speed: 0, vy: 0, weapon: 0, health: 100, alive: true, kills: 0, deaths: 0,
          seen: now(), diedAt: 0, lastShot: [0, 0, 0, 0], pkts: 0, pktWindow: now(), hasState: false,
          lastStateAt: 0, strikes: 0, healWindow: now(), healed: 0 };
    players.set(key, p); ids[id] = p;
    log('entrou', id, name, mode === 1 ? 'CS' : 'BR', key);
  }
  p.seen = now();
  const w = header(T.WELCOME, p.token, 6);
  w[8] = p.id; w[9] = MAX_PLAYERS; w.writeUInt32LE(SEED, 10);
  send(p, w);
  sendRoster(null);
  if (p.mode === 0) sendZone(p);
}

function validNum(...v) { return v.every(n => Number.isFinite(n) && Math.abs(n) < 5000); }

function onState(p, msg) {
  if (msg.length < 8 + 2 + 16 + 4) return;
  const x = msg.readFloatLE(10), y = msg.readFloatLE(14), z = msg.readFloatLE(18), yaw = msg.readFloatLE(22);
  if (!validNum(x, y, z, yaw)) { strike(p, 'posicao invalida (NaN/gigante)'); return; }
  const t0 = now();
  // fora do mapa
  if (Math.abs(x) > MAP_HALF + 20 || Math.abs(z) > MAP_HALF + 20 || y < -10 || y > 260) {
    strike(p, `fora do mapa (${x.toFixed(0)},${y.toFixed(0)},${z.toFixed(0)})`);
    return;   // ignora a posicao impossivel
  }
  // velocidade / teleporte (so com estado anterior e jogador vivo; renascimento reseta)
  if (p.hasState && p.alive && p.lastStateAt) {
    const dt = Math.max(0.02, (t0 - p.lastStateAt) / 1000);
    const dh = Math.hypot(x - p.x, z - p.z), dy = Math.abs(y - p.y);
    if (dh > MAX_SPEED * dt + 3) { strike(p, `teleporte/velocidade ${(dh / dt).toFixed(0)} m/s`, dh > 60 ? 3 : 1); return; }
    if (dy > MAX_VY * dt + 4) { strike(p, `voo vertical ${(dy / dt).toFixed(0)} m/s`); return; }
  }
  p.x = x; p.y = y; p.z = z; p.yaw = yaw; p.flags = msg[26]; p.speed = msg[27]; p.vy = msg.readInt8(28); p.weapon = msg.readInt8(29);
  if (p.weapon < -1 || p.weapon > 3) { strike(p, 'arma invalida'); p.weapon = 0; }
  p.hasState = true; p.lastStateAt = t0;
}

function onHit(p, buf) {
  if (buf.length < 8 + 5) return;
  const targetId = buf[8], dmg = buf.readUInt16LE(9), head = buf[11] ? 1 : 0, wid = buf[12];
  const t = ids[targetId];
  if (!t || t === p || t.mode !== p.mode || !p.alive || !t.alive || wid > 3) return;
  const [wd, rate, range, hm] = WEAPONS[wid];
  const t0 = now();
  if (t0 - p.lastShot[wid] < (1000 / rate) * 0.6) { strike(p, 'cadencia de tiro impossivel'); return; }
  p.lastShot[wid] = t0;
  const maxDmg = Math.round(wd * (head ? hm : 1) + 1);
  if (dmg < 1 || dmg > maxDmg) { strike(p, `dano impossivel ${dmg} (max ${maxDmg})`); return; }
  const dx = t.x - p.x, dz = t.z - p.z, dist = Math.hypot(dx, dz);
  if (dist > range * 1.25 + 8) { strike(p, `acerto longe demais ${dist.toFixed(0)}m`); return; }
  // angulo de mira: o atacante precisa estar olhando mais ou menos para a vitima
  if (dist > 4) {
    const want = Math.atan2(dx, dz);
    let diff = Math.abs(((want - p.yaw) % (Math.PI * 2) + Math.PI * 3) % (Math.PI * 2) - Math.PI);
    if (diff > 1.2) { strike(p, `acerto sem mirar (angulo ${(diff * 57.3).toFixed(0)} graus)`); return; }
  }
  t.health = Math.max(0, t.health - dmg);
  const body = Buffer.alloc(7);
  body.writeUInt16LE((++evCounter) & 0xFFFF, 0); body[2] = p.id; body.writeUInt16LE(dmg, 3); body[5] = t.health; body[6] = head;
  sendEvent(t, T.DAMAGE, body);
  if (t.health <= 0) {
    t.alive = false; t.diedAt = t0; t.deaths++; p.kills++;
    const k = Buffer.alloc(6); k.writeUInt16LE((++evCounter) & 0xFFFF, 0); k[2] = p.id; k[3] = t.id; k[4] = head; k[5] = wid;
    for (const q of sameRoom(p)) sendEvent(q, T.KILL, k);
    log('abate', p.name, '->', t.name);
  }
}

function onPacket(msg, rinfo) {
  if (msg.length < 8 || msg.length > MAX_PKT || msg[0] !== 0x52 || msg[1] !== 0x46) return;
  const type = msg[3];
  if (type === T.HELLO) return onHello(rinfo, msg);
  const p = players.get(rinfo.address + ':' + rinfo.port);
  if (!p || msg.readUInt32LE(4) !== p.token) return;
  const t0 = now();
  if (t0 - p.pktWindow > 1000) { p.pktWindow = t0; p.pkts = 0; }
  if (++p.pkts > 90) { if (p.pkts === 120) strike(p, 'flood de pacotes'); return; }
  p.seen = t0;
  switch (type) {
    case T.STATE: onState(p, msg); break;
    case T.HIT: onHit(p, msg); break;
    case T.PING: { if (msg.length < 12) return; const o = header(T.PONG, p.token, 4); msg.copy(o, 8, 8, 12); send(p, o); break; }
    case T.BYE: removePlayer(p, 'bye'); break;
    case T.RESPAWN:
      if (p.mode === 0) { /* BR: sem renascer */ break; }
      if (!p.alive && t0 - p.diedAt >= RESPAWN_MIN_MS - 500) { p.alive = true; p.health = 100; p.hasState = false; log('renasceu', p.name); }
      break;
    case T.HEAL: {
      if (!p.alive || msg.length < 9) break;
      if (t0 - p.healWindow > 10000) { p.healWindow = t0; p.healed = 0; }
      const want = Math.min(100, msg[8]);
      const gain = Math.max(0, want - p.health);
      if (gain > 55 || p.healed + gain > 110) { strike(p, 'cura impossivel'); break; }
      p.healed += gain;
      p.health = Math.max(p.health, want);
      break;
    }
    case T.SHOT: {
      if (msg.length < 8 + 1 + 24 || !p.alive) return;
      const wid = msg[8];
      if (wid > 3) { strike(p, 'tiro com arma invalida'); return; }
      const o = header(T.SHOT_FX, 0, 1 + 1 + 24);
      o[8] = p.id; msg.copy(o, 9, 8, 33);
      for (const q of sameRoom(p)) if (q !== p) { o.writeUInt32LE(q.token >>> 0, 4); send(q, o); }
      break;
    }
  }
}

function sendSnapshots() {
  tick = (tick + 1) & 0xFFFF;
  for (const mode of [0, 1]) {
    const list = [...players.values()].filter(p => p.hasState && p.mode === mode);
    if (!list.length) continue;
    const body = Buffer.alloc(3 + list.length * 24);
    body.writeUInt16LE(tick, 0); body[2] = list.length;
    list.forEach((p, i) => {
      const o = 3 + i * 24;
      body[o] = p.id; body[o + 1] = (p.flags & 0x7F) | (p.alive ? 0x80 : 0); body[o + 2] = p.health; body[o + 3] = Math.min(255, p.kills);
      body.writeFloatLE(p.x, o + 4); body.writeFloatLE(p.y, o + 8); body.writeFloatLE(p.z, o + 12); body.writeFloatLE(p.yaw, o + 16);
      body[o + 20] = p.speed; body.writeInt8(p.vy, o + 21); body.writeInt8(p.weapon, o + 22);
    });
    for (const p of players.values()) if (p.mode === mode) send(p, Buffer.concat([header(T.SNAPSHOT, p.token, 0), body]));
  }
}

sock.on('message', (m, r) => { try { onPacket(m, r); } catch (e) { log('erro', e.message); } });
sock.on('error', e => { console.error('socket:', e.message); process.exit(1); });
sock.bind(PORT, () => console.log(`RUFIRE servidor v${VERSION} ouvindo em UDP ${PORT} (max ${MAX_PLAYERS}/sala, BR+CS, zona+anti-cheat)`));

setInterval(sendSnapshots, TICK_MS);
setInterval(() => { updateZone(); }, 250);
setInterval(zoneDamage, 1000);
setInterval(() => { for (const p of players.values()) if (p.mode === 0) sendZone(p); }, 1000);
setInterval(() => { const t = now(); for (const p of [...players.values()]) if (t - p.seen > TIMEOUT_MS) removePlayer(p, 'timeout'); }, 1000);
setInterval(() => { if (players.size) sendRoster(null); }, ROSTER_MS);
if (args.includes('--stats')) setInterval(() => console.log(`jogadores: ${players.size}`), 30000);
process.on('SIGINT', () => process.exit(0));
process.on('SIGTERM', () => process.exit(0));
