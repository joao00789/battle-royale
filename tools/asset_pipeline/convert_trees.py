#!/usr/bin/env python3
"""Converte as arvores GLB (Tronco + Folhas, cores por vertice, sem normais) para o formato compacto .brm do jogo:
normais calculadas (folhas = "normal de bola" suavizada pela copa), peso de vento por vertice, cor sRGB e 3 LODs
(LOD1..3 removem folhas e aumentam as que ficam para manter a silhueta). Uso: convert_trees.py <pasta com .glb> <saida>"""
import sys, struct, os, numpy as np
sys.path.insert(0, os.path.dirname(__file__))
from glbtools import load, acc

TREES = {'redonda': 'arvore_redonda', 'pinheiro': 'arvore_pinheiro', 'rosa': 'arvore_rosa', 'salgueiro': 'arvore_salgueiro'}

def srgb(c): return np.clip(c, 0, 1) ** (1 / 2.2)

def build(js, b):
    parts = {}
    for m in js['meshes']:
        p = m['primitives'][0]
        parts[m['name']] = (acc(js, b, p['attributes']['POSITION']).astype(np.float64), acc(js, b, p['attributes']['COLOR_0']).astype(np.float64),
                            acc(js, b, p['indices']).reshape(-1, 3).astype(np.int64))
    return parts['Tronco'], parts['Folhas']

def face_normals(P, I):
    n = np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]])
    l = np.linalg.norm(n, axis=1, keepdims=True); l[l < 1e-12] = 1
    return n / l

def components(P, I):
    par = np.arange(len(P))
    def find(x):
        while par[x] != x: par[x] = par[par[x]]; x = par[x]
        return x
    for a, b2, c in I:
        ra = find(a); par[find(b2)] = ra; par[find(c)] = ra
    root = np.array([find(i) for i in range(len(P))])
    _, comp = np.unique(root, return_inverse=True)
    return comp  # id da folha por vertice

def convert(name, js, b, out):
    (TP, TC, TI), (LP, LC, LI) = build(js, b)
    H = max(TP[:, 1].max(), LP[:, 1].max()); y0 = min(TP[:, 1].min(), 0.0)
    # ---- tronco: normais por vertice (media das faces)
    fn = face_normals(TP, TI); tn = np.zeros_like(TP)
    for k in range(3): np.add.at(tn, TI[:, k], fn)
    tn /= np.maximum(np.linalg.norm(tn, axis=1, keepdims=True), 1e-9)
    tsw = np.clip(((TP[:, 1] - y0) / H) ** 2 * 1.2, 0, 1.2)
    # ---- folhas: folha = componente conexa
    comp = components(LP, LI); nleaf = comp.max() + 1
    cen = np.zeros((nleaf, 3)); cnt = np.zeros(nleaf)
    np.add.at(cen, comp, LP); np.add.at(cnt, comp, 1); cen /= cnt[:, None]
    crown = LP.mean(0); crown[0] = 0; crown[2] = 0
    ball = cen[comp] - crown
    ball /= np.maximum(np.linalg.norm(ball, axis=1, keepdims=True), 1e-9)
    lf = face_normals(LP, LI); ln = np.zeros_like(LP)
    for k in range(3): np.add.at(ln, LI[:, k], lf)
    ln /= np.maximum(np.linalg.norm(ln, axis=1, keepdims=True), 1e-9)
    ln = np.where((ln * ball).sum(1, keepdims=True) < 0, -ln, ln)
    nrm = ball * 0.7 + ln * 0.3; nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-9)
    rad = np.hypot(cen[:, 0], cen[:, 2]); rmax = max(rad.max(), 1e-6)
    t = (cen[:, 1] - y0) / H
    lsw_leaf = np.clip(0.30 + 1.9 * (0.55 * t + 0.45 * rad / rmax), 0, 3.0)   # pontas da copa balancam mais
    lsw = lsw_leaf[comp]
    rng = np.random.default_rng(7)
    order = rng.permutation(nleaf)   # ordem aleatoria estavel: LODs aninhados
    rank = np.empty(nleaf, np.int64); rank[order] = np.arange(nleaf)

    def pack(keepFrac, grow):
        keepLeaf = rank < max(1, int(nleaf * keepFrac))
        vsel = keepLeaf[comp]
        remap = -np.ones(len(LP), np.int64); remap[vsel] = np.arange(vsel.sum())
        tri = LI[vsel[LI].all(1)]
        pos = LP[vsel].copy()
        c = cen[comp[vsel]]
        pos = c + (pos - c) * grow
        P = np.vstack([TP, pos]); N = np.vstack([tn, nrm[vsel]]); C = np.vstack([TC, LC[vsel]]); S = np.concatenate([tsw, lsw[vsel]])
        I = np.vstack([TI, remap[tri] + len(TP)])
        return P, N, srgb(C), S, I

    lods = [pack(1.0, 1.0), pack(0.26, 1.50), pack(0.09, 2.10), pack(0.025, 3.40)]
    with open(out, 'wb') as f:
        f.write(b'BRM1'); f.write(struct.pack('<I', len(lods)))
        for P, N, C, S, I in lods:
            assert len(P) < 65536, (name, len(P))
            f.write(struct.pack('<II', len(P), I.size))
            vb = np.zeros(len(P), dtype=[('p', '<f4', 3), ('n', 'i1', 3), ('s', 'u1'), ('c', 'u1', 3), ('pad', 'u1')])
            vb['p'] = P; vb['n'] = np.round(N * 127).astype(np.int8); vb['s'] = np.clip(np.round(S * 63.75), 0, 255)
            vb['c'] = np.round(np.clip(C, 0, 1) * 255); f.write(vb.tobytes())
            f.write(I.astype('<u2').tobytes())
    print(name, 'altura %.1f' % H, 'folhas', nleaf, 'LOD verts', [len(l[0]) for l in lods], 'tris', [len(l[4]) for l in lods], '->', os.path.getsize(out) // 1024, 'KB')

if __name__ == '__main__':
    src, dst = sys.argv[1], sys.argv[2]
    os.makedirs(dst, exist_ok=True)
    for name, stem in TREES.items():
        path = next(os.path.join(src, f) for f in os.listdir(src) if f.endswith(stem + '.glb'))
        js, b = load(path)
        convert(name, js, b, os.path.join(dst, 'tree_%s.brm' % name))
