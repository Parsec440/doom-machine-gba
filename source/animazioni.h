#ifndef ANIMAZIONI_H
#define ANIMAZIONI_H

#include "explosion_32x32_gba.h" /* esplosione 32x32, 12 frame, palette propria */

/* Animazioni di colpo e di morte delle carte (da includere dopo transizione.h).

   La logica di gioco non cambia: assegna() e sconfitta() tolgono PV e carta dal
   campo subito. L'animazione lavora su un "fantasma" della carta: gli stessi
   tile, con una palette propria (banco 11), disegnati dove la schermata dadi
   mostra la carta bersaglio. Cosi' non tocca pv_campo[], l'ordine di sconfitta()
   ne' danno_previsto(), e la carta si vede dissolvere anche se per la logica e'
   gia' uscita dal campo.

   - colpo: la carta trema e lampeggia di bianco, partono scintille;
   - morte: la carta trema e lampeggia di rosso (overload), poi esplode: la
     palla di fuoco di explosion_32x32_gba.h (12 frame) si apre sopra la carta,
     che si spezza in 16 frammenti 8x8 (i tile della carta, griglia 4x4) che
     cadono, si scuriscono e scompaiono a scaglioni.

   Per fotogramma si scrivono solo qualche decina di voci OAM e 16 colori di
   palette, tutto subito dopo il VBlank: niente DMA e niente ridisegno della UI.
   Gli slot OAM stanno sopra la zona della transizione (64-95).

   Tempi: partono nello stesso fotogramma di SUONA(). S_COLPO dura 21 fotogrammi
   (schiocco, poi tonfo): lo scuotimento segue il tonfo. S_CARTA_KO ha tre note
   che salgono (fotogrammi 3-12) e una nota lunga acuta dal 12: il lampeggio
   rosso accompagna la salita e l'esplosione cade sulla nota lunga. */

#define ATT_X 28 /* posizione dello sprite della carta nel riquadro dell'attacco */
#define ATT_Y 40

enum { FX_NESSUNO, FX_COLPO, FX_MORTE };

/* il file dell'esplosione propone 4 fotogrammi per frame (48 in tutto, quasi
   0,8 s di input bloccato): con 2 dura 24 fotogrammi e finisce con la coda
   della nota lunga di S_CARTA_KO */
#define FX_ESPL_RITARDO 2

#define FX_DUR_COLPO 14
#define FX_SCATTO 12 /* fotogramma della morte in cui la carta esplode */
#define FX_DUR_MORTE (FX_SCATTO + EXPLOSION_FRAME_COUNT * FX_ESPL_RITARDO)

#define FX_N_SCINTILLE 8
#define FX_N_FRAMMENTI 16
/* i numeri bassi stanno sopra: scintille, esplosione, frammenti, carta */
#define FX_SLOT_SCINTILLE 100                                    /* 100-107 */
#define FX_SLOT_ESPLOSIONE (FX_SLOT_SCINTILLE + FX_N_SCINTILLE)  /* 108 */
#define FX_SLOT_FRAMMENTI (FX_SLOT_ESPLOSIONE + 1)               /* 109-124 */
#define FX_SLOT_CARTA (FX_SLOT_FRAMMENTI + FX_N_FRAMMENTI)       /* 125 */

#define FX_BANCO_SCINTILLE 10 /* i banchi 1-9 sono di dadi e carte */
#define FX_BANCO_CARTA 11     /* copia della palette della carta, riscritta a ogni fotogramma */
#define FX_BANCO_ESPLOSIONE 12
#define FX_TILE (TILE_DADI + 7 * 4)  /* subito dopo i 7 volti del dado: 3 tile di scintille */
#define FX_TILE_ESPL (FX_TILE + 3)   /* poi i 12 x 16 tile dell'esplosione */

_Static_assert(FX_SLOT_SCINTILLE >= 64 + TR_SPRITE, "gli slot delle animazioni toccano quelli della transizione");
_Static_assert(FX_SLOT_CARTA < 128, "slot OAM finiti");
_Static_assert(FX_BANCO_SCINTILLE > BANCO_COMUNE && FX_BANCO_ESPLOSIONE < 16, "banchi palette OBJ in conflitto");
_Static_assert(FX_TILE_ESPL + EXPLOSION_FRAME_COUNT * EXPLOSION_TILES_PER_FRAME <= 1024, "tile OBJ finiti");

#define FX_BIANCO COL5(31, 31, 31)
#define FX_ROSSO COL5(31, 4, 2)
#define FX_SCURO COL5(3, 2, 6)
#define FX_GRAV 36 /* gravita' dei frammenti, in 1/256 di pixel per fotogramma al quadrato */

/* scintille: o = bianco, y = giallo, r = arancio; grande, media, brace */
static const char FX_DISEGNO[3][8][9] = {
	{"...yy...", "...oo...", ".y.oo.y.", "yooooooy", "yooooooy", ".y.oo.y.", "...oo...", "...yy..."},
	{"........", "...yy...", "...oo...", "..yooy..", "..yooy..", "...oo...", "...yy...", "........"},
	{"........", "........", "........", "...rr...", "...ry...", "........", "........", "........"},
};

static const signed char FX_SCUOTI[12] = {5, -5, 4, -4, 3, -3, 2, -2, 1, -1, 1, 0};
static const signed char FX_DIR[8][2] = {{4, 0}, {3, 3}, {0, 4}, {-3, 3}, {-4, 0}, {-3, -3}, {0, -4}, {3, -3}};
static const signed char FX_JIT[16] = {-20, 14, 6, -12, 18, -8, 22, -16, 10, -22, 4, 16, -6, 20, -14, 8};

static int fx_tipo = FX_NESSUNO;
static int fx_t = 0;    /* fotogramma corrente dell'animazione */
static int fx_arte = 0; /* indice dei tile della carta (0..N_ARTI-1) */
static unsigned int fx_seme = 7;
static unsigned short fx_pal0[16]; /* palette originale della carta */
static int fx_px[FX_N_FRAMMENTI], fx_py[FX_N_FRAMMENTI]; /* posizione dei frammenti, 8.8 */
static int fx_vx[FX_N_FRAMMENTI], fx_vy[FX_N_FRAMMENTI];
static int fx_s_t0[FX_N_SCINTILLE]; /* fotogramma di partenza, -1 = spenta */
static int fx_s_dir[FX_N_SCINTILLE], fx_s_x[FX_N_SCINTILLE], fx_s_y[FX_N_SCINTILLE];

static int fx_attivo(void) {
	return fx_tipo != FX_NESSUNO;
}

/* un valore casuale solo per l'estetica: non tocca il generatore del gioco */
static unsigned int fx_rnd(void) {
	fx_seme = fx_seme * 1664525u + 1013904223u;
	return fx_seme >> 16;
}

/* carica i tile delle scintille e la loro palette (una volta, all'avvio) */
static void carica_fx(void) {
	volatile unsigned short *pal = (volatile unsigned short *)0x05000200;
	volatile unsigned int *vram = (volatile unsigned int *)0x06010000;
	pal[FX_BANCO_SCINTILLE * 16 + 0] = 0;
	pal[FX_BANCO_SCINTILLE * 16 + 1] = COL5(31, 31, 28);
	pal[FX_BANCO_SCINTILLE * 16 + 2] = COL5(31, 26, 6);
	pal[FX_BANCO_SCINTILLE * 16 + 3] = COL5(31, 13, 3);
	for (int t = 0; t < 3; t++) {
		for (int r = 0; r < 8; r++) {
			unsigned int w = 0;
			for (int p = 0; p < 8; p++) {
				char ch = FX_DISEGNO[t][r][p];
				unsigned int c = ch == 'o' ? 1u : ch == 'y' ? 2u : ch == 'r' ? 3u : 0u;
				w |= c << (4 * p);
			}
			vram[(FX_TILE + t) * 8 + r] = w;
		}
	}
	for (int i = 0; i < EXPLOSION_PALETTE_LEN; i++) pal[FX_BANCO_ESPLOSIONE * 16 + i] = explosion_32x32_pal[i];
	for (int i = 0; i < EXPLOSION_TOTAL_BYTES / 4; i++) vram[FX_TILE_ESPL * 8 + i] = explosion_32x32_tiles[i];
}

/* c spostato verso 'verso' di k ottavi (0 = invariato, 8 = tutto 'verso') */
static unsigned short fx_mescola(unsigned short c, unsigned short verso, int k) {
	int r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
	r += ((verso & 31) - r) * k / 8;
	g += (((verso >> 5) & 31) - g) * k / 8;
	b += (((verso >> 10) & 31) - b) * k / 8;
	return (unsigned short)(r | (g << 5) | (b << 10));
}

/* size: 0 = 8x8, 2 = 32x32 (sprite quadrati, 4 bit) */
static void fx_oam(int slot, int x, int y, int size, int tile, int banco) {
	volatile unsigned short *oam = (volatile unsigned short *)0x07000000;
	oam[slot * 4 + 0] = (unsigned short)(y & 0xFF);
	oam[slot * 4 + 1] = (unsigned short)((x & 0x1FF) | (size << 14));
	oam[slot * 4 + 2] = (unsigned short)(tile | (banco << 12));
}

/* accende 'n' scintille che partono dal fotogramma t0 dal punto (cx, cy) in
   direzioni equidistanti, a partire dalla direzione 'rot' */
static void fx_scintille(int n, int t0, int cx, int cy, int rot) {
	for (int j = 0; j < FX_N_SCINTILLE; j++) {
		if (j >= n) {
			fx_s_t0[j] = -1;
			continue;
		}
		fx_s_t0[j] = t0;
		fx_s_dir[j] = (rot + j * 8 / n) & 7;
		fx_s_x[j] = cx;
		fx_s_y[j] = cy;
	}
}

static void fx_ferma(void) {
	if (fx_tipo == FX_NESSUNO) return;
	for (int s = FX_SLOT_SCINTILLE; s <= FX_SLOT_CARTA; s++) sprite_nascondi(s);
	fx_tipo = FX_NESSUNO;
	fx_t = 0;
}

/* inizia l'animazione sulla carta con i tile 'arte' (morte = 1: esplode).
   Non scrive nulla: il primo fotogramma lo disegna disegna() (o fx_avanza),
   cosi' non si vede mai la carta sparire e tornare. */
static void fx_avvia(int arte, int morte) {
	volatile unsigned short *pal = (volatile unsigned short *)0x05000200;
	int banco = banco_carta(arte);
	for (int i = 0; i < 16; i++) fx_pal0[i] = pal[banco * 16 + i];
	fx_tipo = morte ? FX_MORTE : FX_COLPO;
	fx_t = 0;
	fx_arte = arte;
	if (morte) {
		fx_scintille(0, 0, 0, 0, 0);
	} else {
		fx_scintille(6, 0, ATT_X + 12 + (int)(fx_rnd() % 9) - 4, ATT_Y + 12 + (int)(fx_rnd() % 9) - 4,
		             (int)(fx_rnd() & 7));
	}
}

/* aggiorna la simulazione (non il video) per il fotogramma fx_t */
static void fx_passo(void) {
	if (fx_tipo != FX_MORTE) return;
	if (fx_t == FX_SCATTO) {
		for (int k = 0; k < FX_N_FRAMMENTI; k++) {
			int tx = k & 3, ty = k >> 2;
			fx_px[k] = (ATT_X + tx * 8) << 8;
			fx_py[k] = (ATT_Y + ty * 8) << 8;
			fx_vx[k] = (tx * 2 - 3) * 44 + FX_JIT[k];
			fx_vy[k] = (ty * 2 - 3) * 40 - 150 + FX_JIT[(k * 5 + 3) & 15] * 2;
		}
		fx_scintille(8, FX_SCATTO, ATT_X + 12, ATT_Y + 12, 0);
	} else if (fx_t > FX_SCATTO) {
		for (int k = 0; k < FX_N_FRAMMENTI; k++) {
			fx_px[k] += fx_vx[k];
			fx_py[k] += fx_vy[k];
			fx_vy[k] += FX_GRAV;
		}
	}
}

/* scrive sprite e palette del fotogramma fx_t (da chiamare subito dopo il VBlank) */
static void fx_disegna(void) {
	volatile unsigned short *pal = (volatile unsigned short *)0x05000200;
	int t = fx_t;
	int morte = (fx_tipo == FX_MORTE);
	int frammenti = morte && t >= FX_SCATTO;
	int u = t - FX_SCATTO; /* fotogramma dei frammenti */
	int dx = 0, dy = 0, k = 0;
	unsigned short verso = FX_BIANCO;

	if (!morte) {
		if (t < 12) dx = FX_SCUOTI[t];
		if (t < 2) dy = -2;
		if (t < 4) k = 8 - 2 * t;
	} else if (!frammenti) {
		int amp = 1 + t / 3; /* il tremito cresce fino all'esplosione */
		dx = (t & 1) ? -amp : amp;
		if (t < 3) {
			k = 8 - 3 * t;
		} else {
			verso = FX_ROSSO;
			k = (t & 2) ? 4 : 0;
		}
	} else if (u < 3) {
		k = 8 - 3 * u;
	} else {
		verso = FX_SCURO;
		k = (u - 2) * 8 / 20;
		if (k > 8) k = 8;
	}
	pal[FX_BANCO_CARTA * 16] = fx_pal0[0];
	for (int i = 1; i < 16; i++) pal[FX_BANCO_CARTA * 16 + i] = fx_mescola(fx_pal0[i], verso, k);

	if (!frammenti) {
		fx_oam(FX_SLOT_CARTA, ATT_X + dx, ATT_Y + dy, 2, fx_arte * 16, FX_BANCO_CARTA);
		for (int j = 0; j < FX_N_FRAMMENTI; j++) sprite_nascondi(FX_SLOT_FRAMMENTI + j);
		sprite_nascondi(FX_SLOT_ESPLOSIONE);
	} else {
		sprite_nascondi(FX_SLOT_CARTA);
		int f = u / FX_ESPL_RITARDO; /* fotogramma dell'esplosione */
		if (f < EXPLOSION_FRAME_COUNT) {
			fx_oam(FX_SLOT_ESPLOSIONE, ATT_X, ATT_Y, 2, FX_TILE_ESPL + f * EXPLOSION_TILES_PER_FRAME,
			       FX_BANCO_ESPLOSIONE);
		} else {
			sprite_nascondi(FX_SLOT_ESPLOSIONE);
		}
		for (int j = 0; j < FX_N_FRAMMENTI; j++) {
			int vita = 6 + ((j * 7) & 15); /* scompaiono a scaglioni, lampeggiando */
			int s = FX_SLOT_FRAMMENTI + j;
			if (u >= vita || (u >= vita - 3 && (u & 1))) {
				sprite_nascondi(s);
				continue;
			}
			fx_oam(s, fx_px[j] >> 8, fx_py[j] >> 8, 0, fx_arte * 16 + (j >> 2) * 4 + (j & 3), FX_BANCO_CARTA);
		}
	}

	for (int j = 0; j < FX_N_SCINTILLE; j++) {
		int s = FX_SLOT_SCINTILLE + j;
		int age = t - fx_s_t0[j];
		if (fx_s_t0[j] < 0 || age < 0 || age >= 12) {
			sprite_nascondi(s);
			continue;
		}
		int m = age * (24 - age) / 24; /* vola via rallentando */
		int x = fx_s_x[j] + FX_DIR[fx_s_dir[j]][0] * m;
		int y = fx_s_y[j] + FX_DIR[fx_s_dir[j]][1] * m + age * age / 24;
		fx_oam(s, x, y, 0, FX_TILE + (age < 4 ? 0 : age < 8 ? 1 : 2), FX_BANCO_SCINTILLE);
	}
}

/* passa al fotogramma successivo e lo disegna; restituisce 1 quando
   l'animazione e' appena finita (sprite gia' nascosti, tocca al chiamante
   ridisegnare la schermata vera) */
static int fx_avanza(void) {
	if (fx_tipo == FX_NESSUNO) return 0;
	fx_t++;
	if (fx_t >= (fx_tipo == FX_MORTE ? FX_DUR_MORTE : FX_DUR_COLPO)) {
		fx_ferma();
		return 1;
	}
	fx_passo();
	fx_disegna();
	return 0;
}

#endif
