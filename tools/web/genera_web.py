#!/usr/bin/env python3
"""Genera web/index.html (pagina unica) dal modello web/gioco.html:
estrae la grafica delle carte da source/doom_cards.h (sprite 32x32, 4bpp,
palette BGR555) come PNG incorporati. Uso: python3 tools/web/genera_web.py"""
import base64, io, os, re, sys
from PIL import Image

R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
src = open(os.path.join(R, "source", "doom_cards.h")).read()

# ordine di POOL (template.c) + Doom Core in fondo; palette come in grafica.h
ORDINE = ["misery_extractor", "infernal_power_complex", "design_flaw", "thought_siphone",
          "extinction_collider", "recycling_vats", "synaptic_disruptor", "cerebral_amplifier",
          "pulse_pools", "logic_mainframe", "populace_grinder", "impact_nexus",
          "soul_harvester", "stasis_generator", "hard_cycle_storage", "doom_core"]

def numeri(nome, tipo):
    m = re.search(r"%s\[\d+\][^=]*=\s*\{([^}]*)\}" % re.escape(nome), src)
    return [int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]+", m.group(1))]

def png(nome):
    if nome == "doom_core": pal = numeri("doom_core_pal", "s")
    elif nome == "synaptic_disruptor": pal = numeri("synaptic_disruptor_pal", "s")
    else: pal = numeri("extinction_collider_pal", "s")  # banco comune
    tiles = numeri(nome + "_tiles", "i")
    im = Image.new("RGBA", (32, 32))
    px = im.load()
    for ti in range(16):
        tx, ty = ti % 4, ti // 4
        for r in range(8):
            w = tiles[ti * 8 + r]
            for c in range(8):
                i = (w >> (4 * c)) & 15
                p = pal[i]
                px[tx * 8 + c, ty * 8 + r] = (0, 0, 0, 0) if i == 0 else (
                    ((p & 31) * 255 // 31), (((p >> 5) & 31) * 255 // 31), (((p >> 10) & 31) * 255 // 31), 255)
    b = io.BytesIO(); im.save(b, "PNG")
    return "data:image/png;base64," + base64.b64encode(b.getvalue()).decode()

carte = "[" + ",".join('"%s"' % png(n) for n in ORDINE) + "]"
# icona della home (iOS: 180x180): il Doom Core ingrandito su fondo scuro
nucleo = Image.open(io.BytesIO(base64.b64decode(png("doom_core").split(",")[1])))
icona = Image.new("RGBA", (180, 180), (7, 13, 26, 255))
icona.alpha_composite(nucleo.resize((144, 144), Image.NEAREST), (18, 18))
b = io.BytesIO(); icona.convert("RGB").save(b, "PNG")
ICONA = "data:image/png;base64," + base64.b64encode(b.getvalue()).decode()
tpl = open(os.path.join(R, "web", "gioco.html")).read()
assert "__CARTE__" in tpl
open(os.path.join(R, "web", "index.html"), "w").write(tpl.replace("__CARTE__", carte).replace("__ICONA__", ICONA))
# variante per la pubblicazione come pagina (il contenitore aggiunge doctype/head/body)
if len(sys.argv) > 1:
    a = tpl.replace("__CARTE__", carte).replace("__ICONA__", ICONA)
    a = re.sub(r"<!doctype html>\s*|<html[^>]*>\s*|<head>\s*|</head>\s*|<body>\s*|</body>\s*|</html>\s*", "", a)
    a = re.sub(r'<meta name="(viewport|apple-[^"]*|mobile-web-app-capable|theme-color)"[^>]*>\s*|<link rel="(apple-touch-icon|icon)"[^>]*>\s*|<meta charset="utf-8">\s*', "", a)
    a = a.replace('<title>Doom Machine</title>', '<title>Doom Machine</title>\n<meta name="claude:viewport-fit-sides" content="cover">')
    a = a.replace("padding: env(safe-area-inset-top) 10px calc(env(safe-area-inset-bottom) + 8px);",
                  "padding: 0 max(16px, env(safe-area-inset-right, 0px)) 8px max(16px, env(safe-area-inset-left, 0px));")
    a = a.replace("height: 100dvh;", "height: 100%;")
    a = a.replace("--orange: #ff9f43;\n}", "--orange: #ff9f43;\n  color-scheme: dark;\n}")
    a = a.replace("html, body { margin: 0; height: 100%;", "html, body { margin: 0; height: 100%; overflow: hidden;")
    open(sys.argv[1], "w").write(a)
    print("variante pagina:", sys.argv[1], len(a), "byte")
print("web/index.html scritto (%d byte)" % os.path.getsize(os.path.join(R, "web", "index.html")))
