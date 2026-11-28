#!/usr/bin/env python3
"""Genera 4 sfondi sci-fi 240x160 in tools/sfondi/ (spazio, griglia, reattore, dati).

Uso (dalla radice del repo):  python3 tools/genera_sfondi.py

Deterministico (seed fisso). Ogni immagine e' composta da pochi motivi ripetuti
(tile di pattern, gradienti a dithering ordinato Bayer 4x4 a livello di tile,
stelle e lampade pre-disegnate) cosi' da restare entro i limiti GBA: palette a
15 bit (canali multipli di 8), <= 64 colori, <= 250 tile 8x8 uniche (con
dedup per H/V-flip). Al termine chiama verifica_sfondi per stampare i numeri."""
import os, sys, math, random
import numpy as np
from PIL import Image

W, H = 240, 160
TW, TH = 30, 20
SEED = 440
QUI = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(QUI, "sfondi")
sys.path.insert(0, QUI)

def C(r, g, b):
    """Colore a 15 bit da canali 0..31."""
    return (min(r, 31) << 3, min(g, 31) << 3, min(b, 31) << 3)

def mix(a, b, t):
    return tuple(int(round((x + (y - x) * t) / 8.0)) * 8 for x, y in zip(a, b))

BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]

def tile_vuota(c):
    t = np.zeros((8, 8, 3), np.uint8); t[:, :] = c; return t

def tile_dither(a, b, q):
    """Tile 8x8 con dithering Bayer: q in 0..16 = quantita' di colore b."""
    t = tile_vuota(a)
    for y in range(8):
        for x in range(8):
            if BAYER[y % 4][x % 4] < q:
                t[y, x] = b
    return t

def tile_da_righe(righe, tavolozza):
    t = np.zeros((8, 8, 3), np.uint8)
    for y, r in enumerate(righe):
        for x, ch in enumerate(r):
            t[y, x] = tavolozza[ch]
    return t

class Tela:
    def __init__(self, c=(0, 0, 0)):
        self.a = np.zeros((H, W, 3), np.uint8); self.a[:, :] = c
    def tile(self, tx, ty, t, hf=False, vf=False):
        if hf: t = t[:, ::-1]
        if vf: t = t[::-1, :]
        self.a[ty*8:ty*8+8, tx*8:tx*8+8] = t
    def px(self, x, y, c):
        if 0 <= x < W and 0 <= y < H: self.a[y, x] = c
    def salva(self, nome):
        os.makedirs(OUT, exist_ok=True)
        Image.fromarray(self.a, "RGB").save(os.path.join(OUT, nome + ".png"))

def rampa_tile(rampa, pos):
    """pos continuo 0..len-1 -> tile dithering fra due colori adiacenti."""
    pos = max(0.0, min(len(rampa) - 1.001, pos))
    k = int(pos); q = int(round((pos - k) * 8)) * 2
    if q >= 16: k, q = k + 1, 0
    b = rampa[min(k + 1, len(rampa) - 1)]
    return tile_dither(rampa[k], b, q), k, q

# ---------------------------------------------------------------- 1. SPAZIO
def spazio():
    rng = random.Random(SEED + 1)
    t = Tela()
    R = [C(1, 1, 5), C(2, 1, 8), C(3, 2, 10), C(5, 3, 13), C(8, 4, 15),
         C(12, 5, 16), C(15, 7, 17)]
    liv = {}
    def campo(tx, ty):
        x, y = tx / TW, ty / TH
        base = 0.25 + 0.9 * y
        u = x * 1.0 - y * 1.55
        inv = math.exp(-((u + 0.15) / 0.30) ** 2)
        bande = 0.5 + 0.5 * math.sin(u * 34 + x * 2.5)
        neb = inv * (0.5 + 1.9 * bande)
        return base + neb
    # pianeta in alto a destra: area piatta per le tile coinvolte
    PCX, PCY, PR = 200, 31, 19
    CELLA = 4
    NIV = 3   # livelli di dithering fra due colori della rampa (poche soglie)
    for ty in range(TH):
        for tx in range(TW):
            for y in range(8):
                for x in range(8):
                    # campo smussato: interpolazione fra i centri delle tile
                    fx, fy = ((tx * 8 + x) // CELLA * CELLA + CELLA / 2.0) / 8.0 - 0.5, ((ty * 8 + y) // CELLA * CELLA + CELLA / 2.0) / 8.0 - 0.5
                    p = campo(fx, fy)
                    pq = round(p * NIV) / NIV          # quantizzato a NIV livelli
                    pq = max(0.0, min(len(R) - 1.0, pq))
                    k = int(pq); fr = pq - k
                    thr = (BAYER[y % 4][x % 4] + 0.5) / 16.0
                    kk = k + (1 if fr > thr and k + 1 < len(R) else 0)
                    t.a[ty * 8 + y, tx * 8 + x] = R[kk]
            tl = t.a[ty*8:ty*8+8, tx*8:tx*8+8]
            liv[(tx, ty)] = (0, 0) if (tl == tl[0, 0]).all() and tuple(tl[0, 0]) in (R[0], R[1]) else (9, 9)
    # stelle: tile piatte pre-disegnate (1px, 2x2, croce 3x3)
    bianco, azz, dim = C(28, 29, 31), C(15, 22, 31), C(10, 11, 18)
    var = []
    for (x, y) in [(1, 2), (5, 1), (3, 5), (6, 6), (2, 7), (5, 4)]:
        var.append({(x, y): dim if (x + y) % 2 else azz})
    for (x, y) in [(2, 2), (4, 4), (1, 5)]:
        var.append({(x, y): azz, (x + 1, y): azz, (x, y + 1): dim, (x + 1, y + 1): azz})
    for (x, y) in [(3, 2), (3, 4)]:
        var.append({(x, y): bianco, (x - 1, y): azz, (x + 1, y): azz,
                    (x, y - 1): azz, (x, y + 1): azz})
    for ty in range(TH):
        for tx in range(TW):
            k, q = liv[(tx, ty)]
            if q == 0 and not (tx >= 20 and ty <= 7) and rng.random() < 0.30:
                v = rng.choice(var)
                for (x, y), c in v.items():
                    t.px(tx * 8 + x, ty * 8 + y, c)
    # pianeta con anello
    P = [C(5, 3, 9), C(9, 5, 12), C(14, 8, 15), C(19, 12, 17)]
    ANE = [C(13, 11, 19), C(8, 6, 14)]
    for y in range(0, 56):
        for x in range(168, 240):
            dx, dy = x + 0.5 - PCX, y + 0.5 - PCY
            ell = (dx / 34.0) ** 2 + (dy / 8.5) ** 2
            ell_in = (dx / 27.0) ** 2 + (dy / 6.6) ** 2
            anello = ell_in >= 1.0 and ell <= 1.0
            pian = dx * dx + dy * dy <= PR * PR
            if anello and dy < 0 and not pian:
                t.px(x, y, ANE[1])
            if pian:
                d = math.hypot(dx + 6, dy + 6) / PR
                t.px(x, y, P[3] if d < 0.42 else P[2] if d < 0.85 else P[1] if d < 1.2 else P[0])
            if anello and dy >= 0:
                t.px(x, y, ANE[0] if ell_in * 1.0 > 1.0 and ell < 0.8 else ANE[1])
    t.salva("spazio")

# ---------------------------------------------------------------- 2. GRIGLIA
def griglia():
    rng = random.Random(SEED + 2)
    t = Tela()
    CIELO = [C(1, 0, 4), C(3, 1, 7), C(6, 1, 10), C(10, 2, 12), C(14, 3, 13)]
    TERRA = [C(2, 0, 5), C(1, 0, 3), C(0, 0, 2)]
    # cielo: righe di tile con dithering x-indipendente
    for ty in range(10):
        tl, _, _ = rampa_tile(CIELO, (ty / 9.0) ** 1.5 * 4.0)
        for tx in range(TW): t.tile(tx, ty, tl)
    for ty in range(10, 20):
        tl, _, _ = rampa_tile(TERRA, (ty - 10) / 9.0 * 2.0)
        for tx in range(TW): t.tile(tx, ty, tl)
    # alone sull'orizzonte (due righe di pixel)
    for x in range(W):
        t.px(x, 80, C(20, 5, 18)); t.px(x, 81, C(14, 3, 13))
    # stelle nel cielo alto (tile piatte)
    for ty in range(0, 4):
        for tx in range(TW):
            if rng.random() < 0.10:
                t.px(tx * 8 + rng.choice([1, 3, 5, 6]), ty * 8 + rng.choice([2, 5]), C(14, 12, 22))
    # sole a fasce (disegnato a destra e specchiato)
    SOLE = [C(25, 16, 6), C(26, 12, 7), C(26, 9, 9), C(24, 6, 12), C(20, 4, 13), C(16, 3, 12)]
    cx, cy, r = 120, 79, 44
    gap = {77, 78, 79, 73, 74, 70, 67, 64}
    for y in range(34, 80):
        if y in gap: continue
        c = SOLE[min(5, int((y - 34) / 46.0 * 6))]
        for x in range(120, 240):
            if (x + 0.5 - cx) ** 2 + (y + 0.5 - cy) ** 2 <= r * r:
                t.px(x, y, c)
    # griglia prospettica (metà destra, poi specchio)
    VP = (120, 80)
    for y in range(84, 160):
        f = (y - VP[1]) / 80.0
        col = mix(C(5, 6, 14), C(4, 24, 28), min(1.0, f * 1.4)) if f < 0.7 else C(4, 24, 28)
        col = C(3, 12, 20) if f < 0.25 else C(4, 20, 26) if f < 0.6 else C(5, 27, 30)
        for k in range(0, 6):
            x = int(120 + k * 24 * f)
            t.px(x, y, col)
            if f > 0.5 and k > 0: t.px(x + 1, y, col)
        if k == 0: pass
    for j in range(1, 6):
        y = int(80 + 80 * (j / 6.0) ** 2)
        mc = C(14, 3, 13) if j < 3 else C(18, 4, 17) if j < 5 else C(22, 6, 20)
        for x in range(120, 240):
            t.px(x, y, mc)
            if j >= 4: t.px(x, y + 1, mc)
    t.a[:, :120] = t.a[:, 120:][:, ::-1]
    t.salva("griglia")

# ---------------------------------------------------------------- 3. REATTORE
def reattore():
    rng = random.Random(SEED + 3)
    t = Tela()
    m = {"0": C(1, 1, 3), "1": C(4, 4, 7), "2": C(7, 7, 11), "3": C(2, 2, 4), "4": C(10, 10, 14)}
    # piastra: tile angolo alto-sinistra; le altre 3 sono flip
    def piastra(fondo, riv, lum=None):
        f, hl, sh, rv = fondo
        t8 = tile_vuota(f)
        t8[0, :] = sh; t8[:, 0] = sh
        t8[1, 1:] = hl; t8[1:, 1] = hl
        if riv:
            for (x, y) in [(3, 3), (4, 3), (3, 4), (4, 4)]: t8[y, x] = rv
            t8[5, 4] = t8[4, 5] = t8[5, 5] = sh
        return t8
    F_N = (C(4, 4, 7), C(7, 7, 11), C(1, 1, 3), C(11, 11, 15))
    PIA = piastra(F_N, True)
    def vent(col1, col2):
        t8 = piastra(F_N, False)
        for y in (4, 5):
            t8[y, 3:] = col1
        t8[6, 3:] = col2
        return t8
    PIA_V = vent(C(1, 1, 2), C(2, 2, 3))
    PIA_G = vent(C(24, 10, 2), C(10, 4, 2))      # sfiati incandescenti
    def tinta(base_t, col, a):
        o = base_t.copy()
        for y in range(8):
            for x in range(8):
                o[y, x] = mix(tuple(int(v) for v in base_t[y, x]), col, a)
        return o
    PIA_T1 = tinta(PIA, C(24, 8, 2), 0.22)
    PIA_T2 = tinta(PIA, C(26, 10, 2), 0.42)
    # tubi
    CU = [C(2, 1, 1), C(8, 4, 2), C(21, 11, 5), C(16, 8, 4), C(16, 8, 4), C(9, 4, 2), C(5, 2, 1), C(2, 1, 1)]
    AC = [C(1, 1, 3), C(5, 6, 9), C(12, 14, 18), C(9, 10, 14), C(9, 10, 14), C(6, 7, 10), C(3, 4, 6), C(1, 1, 3)]
    def tubo_h(righe, morsetto=False):
        t8 = np.zeros((8, 8, 3), np.uint8)
        for y in range(8): t8[y, :] = righe[y]
        if morsetto:
            for x in (2, 3, 4, 5):
                for y in range(8): t8[y, x] = mix(tuple(int(v) for v in righe[y]), C(1, 1, 3), 0.45)
            t8[:, 2] = C(1, 1, 3); t8[:, 5] = C(1, 1, 3)
        return t8
    CU_H, AC_H = tubo_h(CU), tubo_h(AC)
    CU_HM, AC_HM = tubo_h(CU, True), tubo_h(AC, True)
    tv = lambda a: np.ascontiguousarray(a.transpose(1, 0, 2))
    SC = (C(5, 5, 8), C(10, 10, 14), C(1, 1, 3), C(14, 14, 18))
    SCATOLA = piastra(SC, True)
    SC_L = {}
    def scatola_luce(col):
        t8 = piastra(SC, False)
        for y in range(2, 6):
            for x in range(2, 6):
                t8[y, x] = col[0]
        for (x, y) in [(3, 3), (4, 3), (3, 4), (4, 4)]: t8[y, x] = col[1]
        return t8
    L_ARA = scatola_luce((C(14, 6, 2), C(30, 18, 6)))
    L_ROS = scatola_luce((C(14, 2, 2), C(30, 8, 6)))
    # zigrinatura/hazard
    HAZ = np.zeros((8, 8, 3), np.uint8)
    for y in range(8):
        for x in range(8):
            HAZ[y, x] = C(17, 8, 2) if (x + y) % 8 < 4 else C(2, 2, 3)
    # circuito: base scura + traccia
    CB, CT, CP = C(2, 2, 4), C(15, 7, 3), C(26, 13, 5)
    def circ(pix):
        t8 = tile_vuota(CB)
        for (x, y) in pix: t8[y, x] = CT
        return t8
    CIR_V = circ([(3, y) for y in range(8)])
    CIR_N = circ([(3, y) for y in range(8)] + [(x, 3) for x in range(4, 8)] + [(4, 2), (4, 4)])
    CIR_P = circ([(3, y) for y in range(8)])
    for (x, y) in [(2, 3), (4, 3), (2, 4), (4, 4), (3, 3), (3, 4)]: CIR_P[y, x] = CP
    # --- composizione
    pesi = [PIA, PIA, PIA, PIA_V]
    for ty in range(TH):
        for tx in range(TW):
            hf, vf = (tx - 1) % 2 == 1, (ty - 2) % 2 == 1
            pl = rng.choice(pesi)
            # una piastra e' formata da 4 tile con lo stesso tipo -> scelgo per piastra
            t.tile(tx, ty, PIA, hf, vf)
    scelta = {}
    for py in range(8):
        for px in range(14):
            scelta[(px, py)] = rng.choice([PIA, PIA, PIA, PIA, PIA_V])
    def piastra_in(tx, ty, forz=None):
        hf, vf = (tx - 1) % 2 == 1, (ty - 2) % 2 == 1
        pl = forz if forz is not None else scelta[((tx - 1) // 2, (ty - 2) // 2)]
        t.tile(tx, ty, pl, hf, vf)
    for ty in range(2, 18):
        for tx in range(1, 29): piastra_in(tx, ty)
    # sfiati incandescenti: piastre intere sopra e sotto
    for (px, py) in [(3, 0), (6, 0), (7, 0), (10, 0), (3, 7), (6, 7), (7, 7), (10, 7)]:
        pass
    for (px, py) in [(2, 0), (11, 0), (2, 7), (11, 7)]:
        for dy in range(2):
            for dx in range(2):
                piastra_in(1 + px * 2 + dx, 2 + py * 2 + dy, PIA_G)
    # cornice: tubi
    for tx in range(1, 29):
        t.tile(tx, 0, CU_HM if tx % 6 == 3 else CU_H)
        t.tile(tx, 19, AC_HM if tx % 6 == 0 else AC_H)
        t.tile(tx, 1, HAZ)
        t.tile(tx, 18, HAZ)
    for ty in range(1, 19):
        t.tile(0, ty, tv(CU_HM) if ty % 6 == 2 else tv(CU_H))
        t.tile(29, ty, tv(AC_HM) if ty % 6 == 5 else tv(AC_H))
    for (tx, ty, s) in [(0, 0, L_ARA), (29, 0, L_ROS), (0, 19, L_ROS), (29, 19, L_ARA)]:
        t.tile(tx, ty, s)
    # canalette di circuiti ai lati interni
    for ty in range(2, 18):
        for tx, hf in ((1, False), (28, True)):
            n = ty % 4
            t.tile(tx, ty, CIR_P if n == 0 else CIR_N if n == 2 else CIR_V, hf)
    # condotti interni: tubo orizzontale alto e basso con scatole e tubi verticali
    for (ty, tub, tubm) in [(4, AC_H, AC_HM), (15, CU_H, CU_HM)]:
        for tx in range(4, 26):
            t.tile(tx, ty, tubm if tx % 5 == 2 else tub)
    for tx in range(5, 25, 1):
        pass
    for tx in (4, 25):
        for ty in range(5, 15):
            t.tile(tx, ty, tv(AC_HM) if ty % 5 == 0 else tv(AC_H))
        t.tile(tx, 4, SCATOLA); t.tile(tx, 15, SCATOLA)
    # lampade con bagliore
    for (tx, ty, lamp) in [(8, 4, L_ARA), (13, 4, L_ROS), (16, 4, L_ARA), (21, 4, L_ROS),
                           (8, 15, L_ROS), (13, 15, L_ARA), (16, 15, L_ROS), (21, 15, L_ARA)]:
        t.tile(tx, ty, lamp)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if (dx or dy) and 2 <= ty + dy <= 17:
                    if not (ty + dy in (4, 15)):
                        hf, vf = (tx + dx - 1) % 2 == 1, (ty + dy - 2) % 2 == 1
                        t.tile(tx + dx, ty + dy, PIA_T2 if (dx == 0 or dy == 0) else PIA_T1, hf, vf)
    t.salva("reattore")

# ---------------------------------------------------------------- 4. DATI
def dati():
    rng = random.Random(SEED + 4)
    t = Tela()
    NERO = C(0, 1, 1)
    COL = {0: None, 1: C(0, 6, 3), 2: C(0, 13, 6), 3: C(3, 22, 9)}
    BIANCO, TESTA = C(24, 31, 26), C(8, 28, 13)
    PAT = [[7, 5, 7, 0, 6, 3, 0, 0], [2, 7, 2, 0, 7, 5, 7, 0], [7, 0, 7, 0, 3, 3, 0, 0]]
    PAT_T = [7, 5, 7, 0, 7, 7, 7, 0]
    NC, NR = 2 * TW, TH   # mezze colonne (4px) x righe tile
    stato = [[None] * NR for _ in range(NC)]   # (luminosita, pattern) o 'T' testa
    for c in range(2, NC - 2):
        y = rng.randrange(-4, 8)
        while y < NR - 1:
            lung = rng.randrange(3, 11)
            if rng.random() < 0.35: y += rng.randrange(1, 4)
            testa = y + lung
            pat = rng.randrange(3)
            for i in range(lung):
                r = testa - 1 - i
                if 0 <= r < NR - 1:
                    lum = 3 if i < 2 else 2 if i < 5 else 1
                    stato[c][r] = (lum, (pat + i) % 3 if i % 2 else pat)
            if 0 <= testa < NR - 1: stato[c][testa] = 'T'
            y = testa + rng.randrange(3, 9)
    def disegna_mezza(t8, x0, s, centro):
        if s is None: return
        if s == 'T':
            righe, col = PAT_T, None
        else:
            righe = PAT[s[1]]
        for yy in range(8):
            for xx in range(3):
                if righe[yy] >> (2 - xx) & 1:
                    if s == 'T':
                        c = BIANCO if yy >= 4 else TESTA
                        if centro: c = COL[2] if yy >= 4 else COL[1]
                    else:
                        lum = min(s[0], 1) if centro else s[0]
                        c = COL[lum]
                    t8[yy, x0 + xx] = c
    for ty in range(1, TH - 1):
        for tx in range(1, TW - 1):
            centro = 6 <= tx <= 23 and 4 <= ty <= 15
            t8 = tile_vuota(NERO)
            disegna_mezza(t8, 0, stato[2 * tx][ty], centro)
            disegna_mezza(t8, 4, stato[2 * tx + 1][ty], centro)
            t.tile(tx, ty, t8)
    # cornice sottile
    LC, LD = C(0, 14, 7), C(0, 6, 3)
    top = tile_vuota(NERO); top[4, :] = LC; top[5, :] = LD
    ang = tile_vuota(NERO); ang[4, 4:] = LC; ang[4:, 4] = LC; ang[5, 5:] = LD; ang[5:, 5] = LD
    lat = tile_vuota(NERO); lat[:, 4] = LC; lat[:, 5] = LD
    for tx in range(1, TW - 1):
        t.tile(tx, 0, top); t.tile(tx, TH - 1, top, False, True)
    for ty in range(1, TH - 1):
        t.tile(0, ty, lat); t.tile(TW - 1, ty, lat, True, False)
    for (tx, ty) in [(0, 0), (TW - 1, 0), (0, TH - 1), (TW - 1, TH - 1)]:
        t.tile(tx, ty, ang, tx > 0, ty > 0)
    t.salva("dati")

def main():
    for f in (spazio, griglia, reattore, dati):
        f()
    import verifica_sfondi
    print("Verifica:")
    return verifica_sfondi.main([])

if __name__ == "__main__":
    sys.exit(main())
