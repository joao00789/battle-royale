#!/usr/bin/env node
// Servidor RUFIRE v1 (UDP). Uma sala, ate 10 jogadores. Sem dependencias (so Node.js >= 16).
// Uso: node server.js [--port 7777] [--max 10] [--log]
'use strict';
const dgram = require('dgram');

const args = process.argv.slice(2);
const opt = (n, d) => { const i = args.indexOf('--' + n); return i >= 0 && args[i + 1] ? args[i + 1] : d; };
const PORT = parseInt(opt('port', process.env.PORT || '7777'), 10);
const MAX_PLAYERS = parseInt(opt('max', '10'), 10);
const VERBOSE = args.includes('--log');
const VERSION = 1, SEED = 20261212;
const TICK_MS = 66, TIMEOUT_MS = 8000, ROSTER_MS = 2000, RESPAWN_MIN_MS = 3000, MAX_PKT = 160;
// mesma tabela de armas do jogo: [dano, tiros/s, alcance (m), multiplicador de cabeca]
const WEAPONS = [[24, 4.5, 120, 1.8], [28, 9, 220, 2.0], [19, 13, 150, 1.8], [95, 0.9, 420, 2.5]];

const T = { HELLO: 1, STATE: 2, HIT: 3, PING: 4, BYE: 5, RESPAWN: 6, HEAL: 7, SHOT: 8,
            WELCOME: 101, SNAPSHOT: 102, ROSTER: 103, DAMAGE: 104, KILL: 105, PONG: 106, REJECT: 107, SHOT_FX: 108 };

const sock = dgram.createSocket({ type: 'udp4', reuseAddr: true });
const players = new Map();      // "ip:porta" -> jogador
const ids = new Array(256).fill(null);
let tick = 0, evCounter = 0;
const log = (...a) => { if (VERBOSE) console.log(new Date().toISOString().slice(11, 19), ...a); };
const now = () => Date.now();

function header(type, token, bodyLen) {
  const b = Buffer.alloc(8 + bodyLen);
  b[0] = 0x52; b[1] = 0x46; b[2] = VERSION; b[3] = type; b.writeUInt32LE(token >>> 0, 4);
  return b;
}
function send(p, buf) { sock.send(Buffer.from(buf), p.port, p.address); }   // copia: o buffer pode ser reutilizado pelo chamador
function sendTo(address, port, buf) { sock.send(Buffer.from(buf), port, address); }
function broadcast(buf, except) { for (const p of players.values()) if (p !== except) send(p, buf); }

function newId() { for (let i = 1; i < 255; i++) if (!ids[i]) return i; return 0; }
function clampName(s) { return s.replace(/[^\p{L}\p{N} _.\-]/gu, '').slice(0, 16) || 'Jogador'; }

function sendRoster(target) {
  const list = [...players.values()];
  const parts = list.map(p => { const n = Buffer.from(p.name, 'utf8'); return Buffer.concat([Buffer.from([p.id, n.length]), n]); });
  const body = Buffer.concat([Buffer.from([list.length]), ...parts]);
  const h = header(T.ROSTER, 0, 0);
  const out = Buffer.concat([h, body]);
  if (target) { out.writeUInt32LE(target.token >>> 0, 4); send(target, out); }
  else for (const p of players.values()) { out.writeUInt32LE(p.token >>> 0, 4); send(p, out); }
}

function sendEvent(p, type, bodyBuf) {   // eventos sao enviados 2x (o cliente descarta repetidos)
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
    if (players.size >= MAX_PLAYERS) { const r = header(T.REJECT, 0, 1); r[8] = 1; sendTo(rinfo.address, rinfo.port, r); return; }
    const id = newId();
    if (!id) return;
    const nl = Math.min(buf[8] || 0, 16, buf.length - 9);
    const name = clampName(buf.slice(9, 9 + nl).toString('utf8'));
    p = { key, address: rinfo.address, port: rinfo.port, id, name, token: (Math.random() * 0xFFFFFFFF) >>> 0 || 1,
          x: 0, y: 0, z: 0, yaw: 0, flags: 16, speed: 0, vy: 0, weapon: 0, health: 100, alive: true, kills: 0, deaths: 0,
          seen: now(), diedAt: 0, lastShot: [0, 0, 0, 0], pkts: 0, pktWindow: now(), hasState: false };
    players.set(key, p); ids[id] = p;
    log('entrou', id, name, key);
  }
  p.seen = now();
  const w = header(T.WELCOME, p.token, 6);
  w[8] = p.id; w[9] = MAX_PLAYERS; w.writeUInt32LE(SEED, 10);
  send(p, w);
  sendRoster(null);
}

function validNum(...v) { return v.every(n => Number.isFinite(n) && Math.abs(n) < 5000); }

function onHit(p, buf) {
  if (buf.length < 8 + 5) return;
  const targetId = buf[8], dmg = buf.readUInt16LE(9), head = buf[11] ? 1 : 0, wid = buf[12];
  const t = ids[targetId];
  if (!t || t === p || !p.alive || !t.alive || wid > 3) return;
  const [wd, rate, range, hm] = WEAPONS[wid];
  const t0 = now();
  if (t0 - p.lastShot[wid] < (1000 / rate) * 0.6) return;         // mais rapido que a arma permite
  p.lastShot[wid] = t0;
  const maxDmg = Math.round(wd * (head ? hm : 1) + 1);
  if (dmg < 1 || dmg > maxDmg) return;                              // dano acima do possivel
  const dx = t.x - p.x, dz = t.z - p.z;
  if (Math.hypot(dx, dz) > range * 1.25 + 8) return;                // longe demais para a arma
  t.health = Math.max(0, t.health - dmg);
  const body = Buffer.alloc(7);
  const ev = (++evCounter) & 0xFFFF;
  body.writeUInt16LE(ev, 0); body[2] = p.id; body.writeUInt16LE(dmg, 3); body[5] = t.health; body[6] = head;
  sendEvent(t, T.DAMAGE, body);
  if (t.health <= 0) {
    t.alive = false; t.diedAt = t0; t.deaths++; p.kills++;
    const k = Buffer.alloc(6); const ev2 = (++evCounter) & 0xFFFF;
    k.writeUInt16LE(ev2, 0); k[2] = p.id; k[3] = t.id; k[4] = head; k[5] = wid;
    for (const q of players.values()) sendEvent(q, T.KILL, k);
    log('abate', p.name, '->', t.name);
  }
}

function onPacket(msg, rinfo) {
  if (msg.length < 8 || msg.length > MAX_PKT || msg[0] !== 0x52 || msg[1] !== 0x46) return;
  const type = msg[3];
  if (type === T.HELLO) return onHello(rinfo, msg);
  const p = players.get(rinfo.address + ':' + rinfo.port);
  if (!p || msg.readUInt32LE(4) !== p.token) return;                // desconhecido ou token errado
  const t0 = now();
  if (t0 - p.pktWindow > 1000) { p.pktWindow = t0; p.pkts = 0; }
  if (++p.pkts > 90) return;                                        // limite de pacotes por segundo
  p.seen = t0;
  switch (type) {
    case T.STATE: {
      if (msg.length < 8 + 2 + 16 + 4) return;
      const x = msg.readFloatLE(10), y = msg.readFloatLE(14), z = msg.readFloatLE(18), yaw = msg.readFloatLE(22);
      if (!validNum(x, y, z, yaw)) return;
      p.x = x; p.y = y; p.z = z; p.yaw = yaw; p.flags = msg[26]; p.speed = msg[27]; p.vy = msg.readInt8(28); p.weapon = msg.readInt8(29);
      p.hasState = true;
      break;
    }
    case T.HIT: onHit(p, msg); break;
    case T.PING: { if (msg.length < 12) return; const o = header(T.PONG, p.token, 4); msg.copy(o, 8, 8, 12); send(p, o); break; }
    case T.BYE: removePlayer(p, 'bye'); break;
    case T.RESPAWN:
      if (!p.alive && t0 - p.diedAt >= RESPAWN_MIN_MS - 500) { p.alive = true; p.health = 100; log('renasceu', p.name); }
      break;
    case T.HEAL: if (p.alive && msg.length >= 9) p.health = Math.max(p.health, Math.min(100, msg[8])); break;
    case T.SHOT: {
      if (msg.length < 8 + 1 + 24 || !p.alive) return;
      const o = header(T.SHOT_FX, 0, 1 + 1 + 24);
      o[8] = p.id; msg.copy(o, 9, 8, 33);
      for (const q of players.values()) if (q !== p) { o.writeUInt32LE(q.token >>> 0, 4); send(q, o); }
      break;
    }
  }
}

function sendSnapshots() {
  tick = (tick + 1) & 0xFFFF;
  const list = [...players.values()].filter(p => p.hasState);
  if (!list.length) return;
  const body = Buffer.alloc(3 + list.length * 24);
  body.writeUInt16LE(tick, 0); body[2] = list.length;
  list.forEach((p, i) => {
    const o = 3 + i * 24;
    body[o] = p.id; body[o + 1] = (p.flags & 0x7F) | (p.alive ? 0x80 : 0); body[o + 2] = p.health; body[o + 3] = Math.min(255, p.kills);
    body.writeFloatLE(p.x, o + 4); body.writeFloatLE(p.y, o + 8); body.writeFloatLE(p.z, o + 12); body.writeFloatLE(p.yaw, o + 16);
    body[o + 20] = p.speed; body.writeInt8(p.vy, o + 21); body.writeInt8(p.weapon, o + 22);
  });
  for (const p of players.values()) {
    const out = Buffer.concat([header(T.SNAPSHOT, p.token, 0), body]);
    send(p, out);
  }
}

sock.on('message', (m, r) => { try { onPacket(m, r); } catch (e) { log('erro', e.message); } });
sock.on('error', e => { console.error('socket:', e.message); process.exit(1); });
sock.bind(PORT, () => console.log(`RUFIRE servidor v${VERSION} ouvindo em UDP ${PORT} (max ${MAX_PLAYERS} jogadores)`));

setInterval(sendSnapshots, TICK_MS);
setInterval(() => { const t = now(); for (const p of [...players.values()]) if (t - p.seen > TIMEOUT_MS) removePlayer(p, 'timeout'); }, 1000);
setInterval(() => { if (players.size) sendRoster(null); }, ROSTER_MS);
if (args.includes('--stats')) setInterval(() => console.log(`jogadores: ${players.size}`), 30000);
process.on('SIGINT', () => process.exit(0));
process.on('SIGTERM', () => process.exit(0));
