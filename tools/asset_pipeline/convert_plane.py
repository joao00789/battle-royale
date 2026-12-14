#!/usr/bin/env python3
"""Aviao GLB (materiais de cor lisa) -> models/plane.brm (BRM1): parte 0 = corpo, partes 1..4 = helices (animadas girando pelo jogo).
Uso: convert_plane.py <aviao.glb> <saida>"""
import sys, os, struct, numpy as np
sys.path.insert(0, os.path.dirname(__file__))
from glbtools import load, acc

def main(src, dst):
    js, b = load(src)
    parts = {'body': [], 'props': []}
    for n in js['nodes']:
        t = np.array(n.get('translation', [0, 0, 0]), dtype=np.float64)
        m = js['meshes'][n['mesh']]
        key = 'props' if 'Propeller' in n['name'] else 'body'
        P, N, C, I = [], [], [], []
        off = 0
        for p in m['primitives']:
            pos = acc(js, b, p['attributes']['POSITION']).astype(np.float64) + t
            nor = acc(js, b, p['attributes']['NORMAL']).astype(np.float64)
            idx = acc(js, b, p['indices']).astype(np.int64).ravel()
            col = np.array(js['materials'][p['material']]['pbrMetallicRoughness'].get('baseColorFactor', [0.8, 0.8, 0.8, 1])[:3]) ** (1 / 2.2)
            P.append(pos); N.append(nor); C.append(np.tile(col, (len(pos), 1))); I.append(idx + off); off += len(pos)
        parts[key].append((np.vstack(P), np.vstack(N), np.vstack(C), np.concatenate(I)))
    body = [np.vstack([p[0] for p in parts['body']]), np.vstack([p[1] for p in parts['body']]), np.vstack([p[2] for p in parts['body']])]
    off = 0; bi = []
    for p in parts['body']: bi.append(p[3] + off); off += len(p[0])
    out = [(body[0], body[1], body[2], np.concatenate(bi))] + parts['props']
    os.makedirs(dst, exist_ok=True)
    with open(os.path.join(dst, 'plane.brm'), 'wb') as f:
        f.write(b'BRM1'); f.write(struct.pack('<I', len(out)))
        for P, N, C, I in out:
            assert len(P) < 65536
            f.write(struct.pack('<II', len(P), I.size))
            vb = np.zeros(len(P), dtype=[('p', '<f4', 3), ('n', 'i1', 3), ('s', 'u1'), ('c', 'u1', 3), ('pad', 'u1')])
            vb['p'] = P; vb['n'] = np.round(N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9) * 127); vb['c'] = np.round(np.clip(C, 0, 1) * 255)
            f.write(vb.tobytes()); f.write(I.astype('<u2').tobytes())
        print('partes', len(out), 'verts', [len(o[0]) for o in out])

if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
