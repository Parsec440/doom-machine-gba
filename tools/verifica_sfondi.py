#!/usr/bin/env python3
"""Verifica gli sfondi in tools/sfondi/*.png: dimensione 240x160, colori a 15 bit,
<= 64 colori distinti, <= 250 tile 8x8 uniche (dedup per H-flip/V-flip).
Esce con codice 1 se un limite e' superato.   Uso: python3 tools/verifica_sfondi.py [file.png ...]"""
import os, sys
import numpy as np
from PIL import Image

MAX_COLORI, MAX_TILE = 64, 250
NOMI = ["spazio", "griglia", "reattore", "dati"]

def analizza(img):
    """Ritorna (dimensione, colori distinti, tile uniche, tutti_15bit)."""
    a = np.array(img.convert("RGB"))
    h, w, _ = a.shape
    colori = np.unique(a.reshape(-1, 3), axis=0)
    ok15 = bool(np.all(colori % 8 == 0))
    idx = {tuple(c): i for i, c in enumerate(colori)}
    m = np.array([[idx[tuple(p)] for p in r] for r in a], dtype=np.uint8)
    visti = set()
    for ty in range(h // 8):
        for tx in range(w // 8):
            t = m[ty*8:ty*8+8, tx*8:tx*8+8]
            varianti = (t, t[:, ::-1], t[::-1, :], t[::-1, ::-1])
            visti.add(min(v.tobytes() for v in varianti))
    return (w, h), len(colori), len(visti), ok15

def main(argv):
    base = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sfondi")
    files = argv or [os.path.join(base, n + ".png") for n in NOMI]
    fallito = False
    for f in files:
        dim, nc, nt, ok15 = analizza(Image.open(f))
        err = []
        if dim != (240, 160): err.append("dimensione %s" % (dim,))
        if not ok15: err.append("colori non a 15 bit")
        if nc > MAX_COLORI: err.append("colori > %d" % MAX_COLORI)
        if nt > MAX_TILE: err.append("tile uniche > %d" % MAX_TILE)
        print("%-12s %dx%d  colori=%2d/%d  tile_uniche=%3d/%d  %s" % (
            os.path.basename(f), dim[0], dim[1], nc, MAX_COLORI, nt, MAX_TILE,
            "OK" if not err else "ERRORE: " + ", ".join(err)))
        fallito |= bool(err)
    return 1 if fallito else 0

if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
