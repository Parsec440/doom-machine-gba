#!/usr/bin/env python3
"""Converte gli sfondi 240x160 (PNG) in source/grafica_tavolo.h: per ognuno tile
8bpp deduplicati (anche specchiati H/V) + mappa 30x20 + palette.

Uso:  python3 tools/converti_sfondo.py source/grafica_tavolo.h a.png b.png ...
L'ordine dei file e' l'ordine delle scelte nel menu Opzioni.

Vincoli per sfondo: max 256 tile uniche (un char block) e max 240 colori;
la palette parte dall'indice 16 perche' 0-15 sono della UI (BG0)."""
import sys
from PIL import Image

def prepara(path):
    im = Image.open(path).convert("RGB")
    assert im.size == (240, 160), path
    px = [((r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)) for r, g, b in im.getdata()]
    usati = sorted(set(px))
    assert len(usati) <= 240, "troppi colori in " + path
    idx = {c: 16 + i for i, c in enumerate(usati)}
    tiles, mappa, visti = [], [], {}
    for ty in range(20):
        for tx in range(30):
            t = [idx[px[(ty * 8 + y) * 240 + tx * 8 + x]] for y in range(8) for x in range(8)]
            trovato = None
            for flip in range(4):  # bit 0 = H, bit 1 = V
                v = [t[(7 - y if flip & 2 else y) * 8 + (7 - x if flip & 1 else x)] for y in range(8) for x in range(8)]
                k = bytes(v)
                if k in visti:
                    trovato = (visti[k], flip); break
            if trovato is None:
                visti[bytes(t)] = len(tiles); tiles.append(t); trovato = (len(tiles) - 1, 0)
            mappa.append(trovato[0] | (trovato[1] << 10))
    assert len(tiles) <= 256, "troppe tile uniche in %s: %d" % (path, len(tiles))
    return usati, tiles, mappa

def main(dst, files):
    o = ["#ifndef GRAFICA_TAVOLO_H", "#define GRAFICA_TAVOLO_H", "",
         "/* GENERATO da tools/converti_sfondo.py - non modificare a mano.", "   Sfondi 240x160, tile 8bpp (palette BG da indice 16). */", "",
         "#define N_SFONDI %d" % len(files), ""]
    info = []
    for n, f in enumerate(files):
        usati, tiles, mappa = prepara(f)
        info.append((len(usati), len(tiles)))
        o.append("static const unsigned short TAV%d_PAL[%d] = {" % (n, len(usati)))
        o.append("\t" + ", ".join("0x%04X" % c for c in usati) + ",")
        o.append("};")
        o.append("static const unsigned int TAV%d_TILE[%d] = {" % (n, len(tiles) * 16))
        for t in tiles:
            ws = [sum(t[r * 8 + k * 4 + j] << (8 * j) for j in range(4)) for r in range(8) for k in range(2)]
            o.append("\t" + ", ".join("0x%08X" % w for w in ws) + ",")
        o.append("};")
        o.append("static const unsigned short TAV%d_MAPPA[600] = {" % n)
        for r in range(20):
            o.append("\t" + ", ".join(str(v) for v in mappa[r * 30:(r + 1) * 30]) + ",")
        o.append("};")
        o.append("")
    o.append("static const unsigned short *const TAV_PAL[N_SFONDI] = {" + ", ".join("TAV%d_PAL" % n for n in range(len(files))) + "};")
    o.append("static const unsigned int *const TAV_TILE[N_SFONDI] = {" + ", ".join("TAV%d_TILE" % n for n in range(len(files))) + "};")
    o.append("static const unsigned short *const TAV_MAPPA[N_SFONDI] = {" + ", ".join("TAV%d_MAPPA" % n for n in range(len(files))) + "};")
    o.append("static const unsigned short TAV_N_COLORI[N_SFONDI] = {" + ", ".join(str(a) for a, b in info) + "};")
    o.append("static const unsigned short TAV_N_TILE[N_SFONDI] = {" + ", ".join(str(b) for a, b in info) + "};")
    o += ["",
          "/* carica lo sfondo 'n' in BG1 (si puo' chiamare in qualsiasi momento) */",
          "static void carica_tavolo(int n) {",
          "\tvolatile unsigned short *pal = (volatile unsigned short *)0x05000000;",
          "\tvolatile unsigned int *vram = (volatile unsigned int *)0x06008000;",
          "\tvolatile unsigned short *map = (volatile unsigned short *)0x0600E000;",
          "",
          "\tfor (int i = 0; i < TAV_N_COLORI[n]; i++) pal[16 + i] = TAV_PAL[n][i];",
          "\tfor (int i = 0; i < TAV_N_TILE[n] * 16; i++) vram[i] = TAV_TILE[n][i];",
          "\tfor (int ty = 0; ty < 32; ty++) {",
          "\t\tfor (int tx = 0; tx < 32; tx++) {",
          "\t\t\tmap[ty * 32 + tx] = (tx < 30 && ty < 20) ? TAV_MAPPA[n][ty * 30 + tx] : 0;",
          "\t\t}",
          "\t}",
          "\t/* BG1: priorita' 2, char block 2, 256 colori, mappa nel blocco 28 */",
          "\t*(volatile unsigned short *)0x0400000A = 2 | (2 << 2) | (1 << 7) | (28 << 8);",
          "}", "", "#endif", ""]
    open(dst, "w").write("\n".join(o))
    print("sfondi:", ", ".join("%s: %d colori %d tile" % (f.split("/")[-1], a, b) for f, (a, b) in zip(files, info)))

main(sys.argv[1], sys.argv[2:])
