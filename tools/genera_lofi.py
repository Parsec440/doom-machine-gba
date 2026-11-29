#!/usr/bin/env python3
"""Sintetizza un loop lofi ORIGINALE (nessun campione esterno) e lo scrive nel
formato della musica del gioco: PCM 8 bit con segno, mono, 16384 Hz.

Uso:  python3 tools/genera_lofi.py data/lofi.bin source/lofi.h data/lofi_basso.bin [anteprima.wav]

Come per tools/converti_musica.py, in coda ai MUS_HEAD campioni si copia
l'inizio (il DMA del gioco legge un poco oltre la fine) e si scrive la copia a
1/4 di volume per i livelli bassi del menu.

Il brano: 80 BPM, 24 battute (A 8 + B 8 + A' 8 = 72 s), do maggiore / la minore,
accordi jazz a 7e e 9e con un piano elettrico FM, basso, batteria boom-bap con
swing, una melodia a note lunghe, eco a nastro, riverbero e fruscio da vinile.
Tutto e' calcolato in modo circolare (note, eco, riverbero e filtri "girano"
dalla fine all'inizio): il loop non ha nessuno stacco.
Richiede numpy e scipy."""
import sys
import numpy as np
from scipy import signal

RATE = 16384
HEAD = 8192
BPM = 80
BEAT = RATE * 60 // BPM          # 12288 campioni: intero, quindi i tempi sono esatti
assert BEAT * BPM == RATE * 60
BAR = 4 * BEAT
BARS = 24
N = BAR * BARS
SWING = 0.08                     # il levare cade a 0,58 invece che a 0,50
rng = np.random.default_rng(440)

# ---------------------------------------------------------------- accordi
# nome: (basso, voicing senza fondamentale); MIDI, 60 = do centrale
ACC = {
    "Dm9":   (38, [53, 57, 60, 64]),
    "G13":   (43, [53, 59, 64]),
    "G7":    (43, [53, 59, 62]),
    "Cmaj9": (36, [52, 55, 59, 62]),
    "Am9":   (45, [55, 59, 60, 64]),
    "Fmaj9": (41, [57, 60, 64, 67]),
    "Em9":   (40, [55, 59, 62, 66]),
    "Em7":   (40, [55, 59, 62, 67]),
    "A7":    (45, [55, 61, 64]),
}
A = ["Dm9", "G13", "Cmaj9", "Am9", "Dm9", "G13", ("Em7", "A7"), ("Dm9", "G7")]
B = ["Fmaj9", "Em9", "Dm9", "Cmaj9", "Fmaj9", ("Em7", "A7"), "Dm9", "G13"]
PROG = A + B + A

# melodia: per battuta, (battito, MIDI, durata in battiti)
MEL_A = [
    [(0.0, 72, 0.9), (1.0, 74, 0.9), (2.0, 76, 1.4), (3.58, 74, 0.4)],
    [(0.0, 71, 1.4), (1.58, 69, 0.4), (2.0, 67, 1.9)],
    [(0.0, 67, 0.9), (1.0, 71, 0.9), (2.0, 72, 0.9), (3.0, 74, 0.9)],
    [(0.0, 72, 1.4), (1.58, 71, 0.4), (2.0, 69, 1.9)],
    [(0.5, 69, 0.4), (1.0, 72, 0.9), (2.0, 74, 0.9), (3.0, 76, 0.9)],
    [(0.0, 77, 1.4), (1.58, 76, 0.4), (2.0, 74, 1.9)],
    [(0.0, 71, 0.9), (1.0, 67, 0.9), (2.0, 69, 0.9), (3.0, 73, 0.9)],
    [(0.0, 74, 1.4), (1.58, 72, 0.4), (2.0, 71, 0.9), (3.0, 67, 0.9)],
]
MEL_B = [
    [(0.0, 76, 1.4), (1.58, 72, 0.4), (2.0, 69, 1.9)],
    [(0.0, 71, 0.9), (1.0, 74, 0.9), (2.0, 76, 1.4), (3.58, 74, 0.4)],
    [(0.0, 72, 1.4), (1.58, 69, 0.4), (2.0, 65, 0.9), (3.0, 69, 0.9)],
    [(0.0, 72, 0.9), (1.0, 71, 0.9), (2.0, 67, 1.9)],
    [(0.5, 69, 0.4), (1.0, 72, 0.9), (2.0, 76, 0.9), (3.0, 79, 0.9)],
    [(0.0, 76, 0.9), (1.0, 74, 0.9), (2.0, 73, 0.9), (3.0, 76, 0.9)],
    [(0.0, 74, 1.4), (1.58, 72, 0.4), (2.0, 69, 1.9)],
    [(0.0, 71, 0.9), (1.0, 74, 0.9), (2.0, 77, 1.4), (3.58, 76, 0.4)],
]
# nell'ultima sezione la melodia e' la stessa della prima, ma piu' rada (respira)
MEL_A2 = [m if i % 2 == 0 else m[:2] for i, m in enumerate(MEL_A)]
MELODIA = MEL_A + MEL_B + MEL_A2

# ---------------------------------------------------------------- buffer
TAIL = RATE * 3                     # code (riverbero, eco, note) che si ripiegano sull'inizio
bufs = {k: np.zeros(N + TAIL) for k in ("piano", "basso", "mel", "batt")}


def hz(m):
    return 440.0 * 2.0 ** ((m - 69) / 12.0)


def posiz(bar, beat):
    return bar * BAR + int(round(beat * BEAT))


def metti(nome, start, x):
    b = bufs[nome]
    start %= N                      # una nota appena prima dell'inizio rientra dalla fine del loop
    end = min(start + len(x), len(b))
    b[start:end] += x[: end - start]


def env_ad(n, att, tau, durata, rel):
    """attacco lineare, decadimento esponenziale, rilascio alla fine della durata"""
    t = np.arange(n) / RATE
    e = np.exp(-t / tau)
    a = int(att * RATE)
    if a > 0:
        e[:a] *= np.linspace(0, 1, a)
    fine = int(durata * RATE)
    r = int(rel * RATE)
    if fine < n:
        g = np.ones(n)
        g[fine : fine + r] = np.linspace(1, 0, min(r, n - fine))
        g[fine + r :] = 0
        e *= g
    return e


def rhodes(m, durata, vel):
    f = hz(m)
    rel = 0.12
    n = int((durata + rel) * RATE) + 1
    t = np.arange(n) / RATE
    ind = 0.35 + 1.9 * np.exp(-t / 0.22) * (0.6 + 0.4 * vel)       # timbro che si addolcisce
    ph = 2 * np.pi * f * t
    y = np.sin(ph + ind * np.sin(ph))
    tine = 0.25 * np.sin(2 * np.pi * f * 7.0 * t) * np.exp(-t / 0.05) if f * 7 < 7000 else 0
    y = y + tine
    y *= 1 + 0.10 * np.sin(2 * np.pi * 4.4 * t + rng.uniform(0, 6.28))  # tremolo lento
    return y * env_ad(n, 0.004, 1.7, durata, rel) * vel


def pluck(m, durata, vel):
    f = hz(m)
    rel = 0.10
    n = int((durata + rel) * RATE) + 1
    t = np.arange(n) / RATE
    y = np.sin(2 * np.pi * f * t) + 0.30 * np.sin(2 * np.pi * 2 * f * t) * np.exp(-t / 0.18) \
        + 0.10 * np.sin(2 * np.pi * 3 * f * t) * np.exp(-t / 0.08)
    y *= 1 + 0.05 * np.sin(2 * np.pi * 5.0 * t)
    return y * env_ad(n, 0.010, 0.9, durata, rel) * vel


def basso(m, durata, vel):
    f = hz(m)
    rel = 0.06
    n = int((durata + rel) * RATE) + 1
    t = np.arange(n) / RATE
    # fondamentale + 2a e 3a armonica: si sente anche sull'altoparlante piccolo del GBA
    y = np.sin(2 * np.pi * f * t) + 0.55 * np.sin(2 * np.pi * 2 * f * t) + 0.18 * np.sin(2 * np.pi * 3 * f * t)
    return y * env_ad(n, 0.008, 0.55, durata, rel) * vel


def rumore(n):
    return rng.standard_normal(n)


def passa(x, tipo, f, ordine=2):
    sos = signal.butter(ordine, f, tipo, fs=RATE, output="sos")
    return signal.sosfilt(sos, x)


def cassa(vel):
    n = int(0.36 * RATE)
    t = np.arange(n) / RATE
    fr = 46 + 118 * np.exp(-t / 0.028)
    ph = 2 * np.pi * np.cumsum(fr) / RATE
    y = np.sin(ph) * np.exp(-t / 0.11)
    y += 0.5 * np.sin(2 * ph) * np.exp(-t / 0.04)       # armonica: la cassa si sente anche sul piccolo
    y[:30] += np.linspace(0.4, 0, 30)                  # click
    return y * vel


def rullante(vel, corto=False):
    n = int((0.16 if corto else 0.30) * RATE)
    t = np.arange(n) / RATE
    ru = passa(passa(rumore(n), "high", 1100), "low", 6500)
    y = ru * np.exp(-t / (0.045 if corto else 0.085)) * 0.9
    y += 0.45 * np.sin(2 * np.pi * 185 * t) * np.exp(-t / 0.05)
    return y * vel


def hat(vel, aperto=False):
    n = int((0.30 if aperto else 0.07) * RATE)
    t = np.arange(n) / RATE
    ru = passa(rumore(n), "high", 4800, 3)
    return ru * np.exp(-t / (0.12 if aperto else 0.016)) * vel * 0.55


# ---------------------------------------------------------------- scrittura del brano
def umano(ms=9):
    return int(rng.uniform(-ms, ms) * RATE / 1000)


# schemi del piano: (battito, durata, forza) per le due battute alternate
PIANO_PARI = [(0.0, 2.3, 0.85), (2.58, 0.7, 0.60), (3.58, 0.40, 0.50)]
PIANO_DISP = [(0.0, 1.3, 0.85), (1.58, 1.1, 0.62), (3.0, 0.9, 0.58)]

for bar, acc in enumerate(PROG):
    if isinstance(acc, tuple):
        meta = [(acc[0], 0.0, 2.0), (acc[1], 2.0, 2.0)]
    else:
        meta = [(acc, 0.0, 4.0)]
    for nome, b0, ln in meta:
        bs, voic = ACC[nome]
        schema = PIANO_PARI if bar % 2 == 0 else PIANO_DISP
        for (bt, du, vel) in schema:
            if not (b0 <= bt < b0 + ln):
                continue
            du = min(du, b0 + ln - bt)
            for i, m in enumerate(voic):                            # accordo arpeggiato leggermente
                metti("piano", posiz(bar, bt) + umano() + i * int(0.014 * RATE),
                      rhodes(m, du * BEAT / RATE, vel * (0.85 + 0.15 * rng.random()) / len(voic) ** 0.5))
        # basso: fondamentale, quinta, fondamentale
        for (bt, du, vel, tr) in [(0.0, 1.3, 0.95, 0), (1.58, 0.7, 0.70, 7), (2.58, 0.9, 0.85, 0)]:
            if b0 <= bt < b0 + ln:
                du = min(du, b0 + ln - bt)
                metti("basso", posiz(bar, bt) + umano(5), basso(bs + tr, du * BEAT / RATE, vel))

# melodia
for bar, note in enumerate(MELODIA):
    for (bt, m, du) in note:
        metti("mel", posiz(bar, bt) + umano(12), pluck(m, du * BEAT / RATE, 0.55 + 0.2 * rng.random()))

# batteria: intensita' per battuta (0 = solo hat leggero, 1 = completa)
for bar in range(BARS):
    sez = bar // 8
    pieno = not (sez == 0 and bar % 8 < 4)
    for k in range(8):                                               # hat in ottavi con swing
        bt = k * 0.5 + (SWING if k % 2 else 0.0)
        acc = (0.9 if k % 4 == 0 else 0.55 if k % 2 == 0 else 0.35) * (0.85 + 0.3 * rng.random())
        metti("batt", posiz(bar, bt) + umano(4), hat(acc * (1.0 if pieno else 0.7)))
    if pieno:
        metti("batt", posiz(bar, 0.0) + umano(4), cassa(0.95))
        metti("batt", posiz(bar, 2.5 + SWING) + umano(4), cassa(0.80))
        if bar % 4 == 3:
            metti("batt", posiz(bar, 3.5 + SWING) + umano(4), cassa(0.55))
        metti("batt", posiz(bar, 1.0) + umano(5), rullante(0.85))
        metti("batt", posiz(bar, 3.0) + umano(5), rullante(0.90))
        if bar % 2 == 1:
            metti("batt", posiz(bar, 3.5 + SWING) + umano(5), rullante(0.28, corto=True))
        if sez == 1 and bar % 2 == 1:
            metti("batt", posiz(bar, 3.5 + SWING) + umano(3), hat(0.9, aperto=True))
    else:
        metti("batt", posiz(bar, 0.0), cassa(0.7))
        metti("batt", posiz(bar, 2.0) + umano(5), rullante(0.35, corto=True))
    if bar == BARS - 1:                                              # piccolo fill per tornare all'inizio
        for j, bt in enumerate((3.0, 3.25, 3.5, 3.75)):
            metti("batt", posiz(bar, bt) + umano(2), rullante(0.30 + 0.15 * j, corto=True))


# ---------------------------------------------------------------- mix circolare
def piega(x):
    """le code oltre la fine rientrano all'inizio: il loop e' continuo"""
    y = x[:N].copy()
    y[: len(x) - N] += x[N:]
    return y


def circ(f, x):
    """applica un filtro su tre copie e tiene quella centrale: nessun transitorio al giro"""
    return f(np.tile(x, 3))[N : 2 * N]


tr = {k: piega(v) for k, v in bufs.items()}

# eco a nastro (3/8 di battuta... tre ottavi) sul piano e sulla melodia, circolare
def eco(x, ritardo, fb, n):
    xs = circ(lambda z: passa(z, "low", 2400), x)
    y = np.zeros(N)
    for k in range(1, n + 1):
        y += (fb ** k) * np.roll(xs, k * ritardo)
    return y


piano = tr["piano"]
mel = tr["mel"]
eco_pm = eco(piano * 0.7 + mel * 1.0, int(BEAT * 0.75), 0.42, 6)

# riverbero: risposta all'impulso di rumore che decade, convoluzione circolare via FFT
ir_n = int(1.1 * RATE)
t_ir = np.arange(ir_n) / RATE
ir = passa(rumore(ir_n), "low", 3000) * np.exp(-t_ir / 0.32)
ir[: int(0.012 * RATE)] *= np.linspace(0, 1, int(0.012 * RATE))
ir /= np.sqrt((ir ** 2).sum())
IRF = np.fft.rfft(ir, N)


def riverbero(x):
    return np.fft.irfft(np.fft.rfft(x) * IRF, N)


mix = (piano * 0.62 + mel * 0.50 + tr["basso"] * 0.80 + tr["batt"] * 0.78
       + eco_pm * 0.40
       + riverbero(piano * 0.9 + mel * 1.1 + tr["batt"] * 0.12) * 0.55)

# nastro: passa-alto leggero, passa-basso (si perdono gli acuti), saturazione dolce
mix = circ(lambda z: passa(z, "high", 38), mix)
mix = circ(lambda z: passa(z, "low", 4300, 2), mix)
mix = np.tanh(1.5 * mix / np.abs(mix).max()) / np.tanh(1.5)

# vinile: fruscio e scoppiettii (rumore periodico = circolare)
fruscio = circ(lambda z: passa(z, "low", 3500), rumore(N)) * 0.004
scoppi = np.zeros(N)
for p in rng.integers(0, N, size=int(N / RATE * 14)):
    a = rng.choice([-1, 1]) * rng.uniform(0.01, 0.05)
    k = int(rng.uniform(0.0006, 0.003) * RATE)
    scoppi[p : p + k] += a * np.exp(-np.arange(min(k, N - p)) / (k / 3))
mix = mix + fruscio + scoppi

# stessa sonorita' del brano attuale (RMS circa -13 dBFS) con picchi sotto il fondo scala
rms_voluto = 0.181
mix *= rms_voluto / np.sqrt((mix ** 2).mean())
mix = np.tanh(mix * 1.15) / 1.15
mix *= 0.95 / np.abs(mix).max()

# 8 bit con un poco di dither
q = np.round(mix * 127 + rng.triangular(-0.5, 0, 0.5, N)).clip(-127, 127).astype(np.int8)
qb = np.round(mix * 0.25 * 127 + rng.triangular(-0.5, 0, 0.5, N)).clip(-127, 127).astype(np.int8)


def main(dst_bin, dst_h, dst_basso, wav=None):
    open(dst_bin, "wb").write(np.concatenate([q, q[:HEAD]]).tobytes())
    open(dst_basso, "wb").write(np.concatenate([qb, qb[:HEAD]]).tobytes())
    open(dst_h, "w").write(
        "#ifndef LOFI_H\n#define LOFI_H\n\n"
        "/* GENERATO da tools/genera_lofi.py - non modificare a mano.\n"
        "   data/lofi.bin = LOFI_LEN campioni + LOFI_HEAD campioni di coda (copia dell'inizio). */\n"
        "#define LOFI_LEN %d\n#define LOFI_HEAD %d\n\n#endif\n" % (N, HEAD))
    if wav:
        import wave
        w = wave.open(wav, "wb")
        w.setnchannels(1); w.setsampwidth(1); w.setframerate(RATE)
        w.writeframes((q.astype(np.int16) + 128).astype(np.uint8).tobytes())
        w.close()
    print("lofi: %d campioni (%.1f s, %d battute a %d BPM), file %d byte"
          % (N, N / RATE, BARS, BPM, N + HEAD))


main(*sys.argv[1:5])
