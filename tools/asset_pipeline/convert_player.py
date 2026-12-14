#!/usr/bin/env python3
"""Converte o personagem (GLB em T-pose, sem esqueleto) para o formato do jogo:
 - cria um esqueleto de 17 ossos e calcula os pesos de pele pela distancia a cada osso (capsulas com raio por osso)
 - grava models/player.brp (BRP1) e models/player_base.jpg (textura reduzida para 1024).
Uso: convert_player.py <player.glb> <saida>"""
import sys, os, struct, io, numpy as np
sys.path.insert(0, os.path.dirname(__file__))
from glbtools import load, acc
from PIL import Image

# ossos: nome, pai, ponto inicial (junta), ponto final, raio de influencia. Unidades do modelo (altura 1.0, frente = +z, esquerda = +x).
BONES = [
 ('hips', -1, (0,-0.07,0), (0,0.02,0), 0.15),
 ('spine', 0, (0,0.02,0), (0,0.14,0), 0.14),
 ('chest', 1, (0,0.14,0), (0,0.27,0), 0.15),
 ('neck', 2, (0,0.27,0), (0,0.35,0), 0.055),
 ('head', 3, (0,0.35,0), (0,0.50,0), 0.12),
 ('uarmL', 2, (0.075,0.262,0), (0.265,0.258,0), 0.06),
 ('farmL', 5, (0.265,0.258,0), (0.375,0.256,0), 0.05),
 ('handL', 6, (0.375,0.256,0), (0.45,0.256,0), 0.06),
 ('uarmR', 2, (-0.075,0.262,0), (-0.265,0.258,0), 0.06),
 ('farmR', 8, (-0.265,0.258,0), (-0.375,0.256,0), 0.05),
 ('handR', 9, (-0.375,0.256,0), (-0.45,0.256,0), 0.06),
 ('thighL', 0, (0.06,-0.085,0), (0.065,-0.285,0), 0.075),
 ('shinL', 11, (0.065,-0.285,0), (0.068,-0.455,0), 0.06),
 ('footL', 12, (0.068,-0.455,0), (0.07,-0.5,0.12), 0.06),
 ('thighR', 0, (-0.06,-0.085,0), (-0.065,-0.285,0), 0.075),
 ('shinR', 14, (-0.065,-0.285,0), (-0.068,-0.455,0), 0.06),
 ('footR', 15, (-0.068,-0.455,0), (-0.07,-0.5,0.12), 0.06),
]

def seg_dist(P, a, b):
    a = np.array(a); b = np.array(b); ab = b - a
    t = np.clip(((P - a) @ ab) / (ab @ ab), 0, 1)
    return np.linalg.norm(P - (a + t[:, None] * ab), axis=1)

def main(src, dst):
    js, b = load(src)
    p = js['meshes'][0]['primitives'][0]; at = p['attributes']
    P = acc(js, b, at['POSITION']).astype(np.float64); N = acc(js, b, at['NORMAL']).astype(np.float64)
    UV = acc(js, b, at['TEXCOORD_0']).astype(np.float64); I = acc(js, b, p['indices']).astype(np.int64).ravel()
    nb = len(BONES)
    D = np.stack([seg_dist(P, bn[2], bn[3]) / bn[4] for bn in BONES], 1)
    W = np.exp(-(D ** 2) * 1.6)
    # pernas: cada vertice so pode pertencer a perna do seu lado (x) -> evita "colar" as pernas
    for i, bn in enumerate(BONES):
        if bn[0].endswith('L'):
            if bn[0].startswith(('thigh','shin','foot')): W[P[:,0] < -0.005, i] = 0
        if bn[0].endswith('R'):
            if bn[0].startswith(('thigh','shin','foot')): W[P[:,0] > 0.005, i] = 0
    # bracos: so acima da altura dos ombros ate a ponta (evita o torso puxar do braco e vice-versa)
    for i, bn in enumerate(BONES):
        if bn[0][:3] in ('uar','far','han'):
            side = 1 if bn[0].endswith('L') else -1
            W[P[:,0] * side < 0.02, i] *= 0.02 if False else 1.0
    idx = np.argsort(-W, 1)[:, :4]
    w4 = np.take_along_axis(W, idx, 1)
    w4 /= np.maximum(w4.sum(1, keepdims=True), 1e-9)
    # reduz influencia minima
    w4[w4 < 0.04] = 0; w4 /= np.maximum(w4.sum(1, keepdims=True), 1e-9)
    print('vertices', len(P), 'tris', len(I) // 3, 'peso dominante medio %.2f' % w4[:, 0].mean())
    os.makedirs(dst, exist_ok=True)
    with open(os.path.join(dst, 'player.brp'), 'wb') as f:
        f.write(b'BRP1'); f.write(struct.pack('<II', len(P), len(I)))
        vb = np.zeros(len(P), dtype=[('p','<f4',3),('n','i1',3),('pad','u1'),('uv','<f4',2),('j','u1',4),('w','u1',4)])
        vb['p'] = P; vb['n'] = np.round(N * 127); vb['uv'] = UV; vb['j'] = idx; vb['w'] = np.round(w4 * 255)
        f.write(vb.tobytes()); f.write(I.astype('<u2').tobytes())
    # textura base (imagem do material baseColor)
    mat = js['materials'][p['material']]
    ti = mat['pbrMetallicRoughness']['baseColorTexture']['index']
    img = js['images'][js['textures'][ti]['source']]
    bv = js['bufferViews'][img['bufferView']]
    data = b[bv.get('byteOffset', 0): bv.get('byteOffset', 0) + bv['byteLength']]
    im = Image.open(io.BytesIO(data)).convert('RGB').resize((1024, 1024), Image.LANCZOS)
    im.save(os.path.join(dst, 'player_base.jpg'), quality=88)
    # debug: cor por osso dominante
    np.save('/tmp/player_dbg.npy', np.c_[P, idx[:, 0]])
    print('ok')

if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
