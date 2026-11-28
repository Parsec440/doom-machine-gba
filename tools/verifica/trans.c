#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "audio.h"
#undef SUONA
#define SUONA(s) ((void)0)
#undef CAMPIONE
#define CAMPIONE(i) ((void)(i))
#define main game_main
#include "template.c"
#undef main

typedef struct { unsigned short hofs; unsigned int tiles[0x5000 / 4]; unsigned short map[1024]; unsigned short oam[512]; } Fotogramma;
static Fotogramma FR[40]; static int nFR = 0, cattura = 0;
void VBlankIntrWait(void) {
	if (!cattura || nFR >= 40) return;
	Fotogramma *f = &FR[nFR++];
	f->hofs = *(volatile unsigned short *)0x04000010;
	memcpy(f->tiles, (void *)0x06000000, sizeof f->tiles);
	memcpy(f->map, (void *)0x0600F000, sizeof f->map);
	memcpy(f->oam, (void *)0x07000000, sizeof f->oam);
}
static unsigned int OLD[N_PAROLE], NEW[N_PAROLE];
static int px_tela(const unsigned int *t, int x, int y) { return (t[((y >> 3) * TILE_COL + (x >> 3)) * 8 + (y & 7)] >> ((x & 7) * 4)) & 15; }
static int fails = 0, totale = 0;
#define CHECK(c, ...) do { totale++; if (!(c)) { fails++; if (fails < 25) { printf("FAIL: " __VA_ARGS__); printf("\n"); } } } while (0)

static void stato_titolo(void) { iniziata = 0; codex = 0; titolo_voce = 0; }
static void stato_codex(void) { iniziata = 0; codex = 1; codex_cursore = 3; }
static void stato_dadi(void) { nuova_partita(); vista = 0; vedi_ciclo = 0; n_dadi = 6; tira(); }
static void stato_carte(void) { nuova_partita(); for (int i = 0; i < 4; i++) entra_carta(); vista = 1; vedi_ciclo = 0; cursore = 1; }
static void stato_ciclo(void) { stato_carte(); vedi_ciclo = 1; }
static void stato_fine(void) { nuova_partita(); vista = 0; vinto = 1; }
static void azzera(void) { vinto = perso = pausa = conferma = 0; vedi_ciclo = 0; }

static void scenario(const char *nome, void (*da)(void), void (*a)(void), int dir_attesa) {
	azzera(); schermata_precedente = -1; cattura = 0;
	da(); disegna();            /* schermata di partenza (nessuna transizione: precedente = -1) */
	memcpy(OLD, tela, sizeof OLD);
	unsigned short oam_vecchio[TR_SPRITE * 4]; tr_leggi_oam(oam_vecchio);
	azzera(); a();
	nFR = 0; cattura = 1; disegna(); cattura = 0;
	memcpy(NEW, tela, sizeof NEW);
	int dir = dir_attesa;
	CHECK(nFR == TR_FRAME + 1, "%s: frame catturati %d invece di %d", nome, nFR, TR_FRAME + 1);
	int o_prec = -1;
	for (int k = 1; k <= TR_FRAME; k++) {
		Fotogramma *f = &FR[k];
		int o = dir > 0 ? f->hofs : ((-(int)f->hofs) & 0x1FF);
		CHECK(o > o_prec && o <= 240, "%s frame %d: offset %d non crescente (prec %d)", nome, k, o, o_prec);
		o_prec = o;
		int errori = 0;
		for (int y = 0; y < SCHERMO_H && errori < 3; y++) for (int x = 0; x < SCHERMO_W; x++) {
			int p = (x + f->hofs) & 255;
			int tile = f->map[(y >> 3) * 32 + (p >> 3)] & 0x3FF;
			int got = (f->tiles[tile * 8 + (y & 7)] >> ((p & 7) * 4)) & 15;
			int atteso;
			if (dir > 0) atteso = x < SCHERMO_W - o ? px_tela(OLD, x + o, y) : px_tela(NEW, x - (SCHERMO_W - o), y);
			else atteso = x >= o ? px_tela(OLD, x - o, y) : px_tela(NEW, x - o + SCHERMO_W, y);
			if (got != atteso) { errori++; CHECK(0, "%s frame %d (o=%d) pixel (%d,%d): %d invece di %d", nome, k, o, x, y, got, atteso); break; }
		}
		CHECK(errori == 0, "%s frame %d: schermata non corretta", nome, k);
	}
	CHECK(o_prec == 240, "%s: l'ultimo offset e' %d, non 240", nome, o_prec);
	/* stato finale: VRAM = schermata nuova, mappa identita', nessuno scorrimento */
	volatile unsigned int *vram = (volatile unsigned int *)0x06000000;
	int diff = 0; for (int i = 0; i < N_PAROLE; i++) if (vram[i] != NEW[i]) diff++;
	CHECK(diff == 0, "%s: %d word di VRAM diversi dalla nuova schermata", nome, diff);
	volatile unsigned short *map = (volatile unsigned short *)0x0600F000;
	int mdiff = 0; for (int ty = 0; ty < 32; ty++) for (int tx = 0; tx < 32; tx++) {
		int atteso = (tx < TILE_COL && ty < TILE_RIG) ? ty * TILE_COL + tx : TILE_VUOTO; if (map[ty * 32 + tx] != atteso) mdiff++; }
	CHECK(mdiff == 0, "%s: mappa non ripristinata (%d)", nome, mdiff);
	CHECK(*(volatile unsigned short *)0x04000010 == 0, "%s: HOFS finale non zero", nome);
	volatile unsigned short *oam = (volatile unsigned short *)0x07000000;
	int odiff = 0; unsigned short nuovo[TR_SPRITE * 4]; tr_leggi_oam(nuovo);
	for (int i = 0; i < TR_SPRITE * 4; i++) if (nuovo[i] != oam_b[i]) odiff++;
	CHECK(odiff == 0, "%s: OAM finale diverso dagli sprite nuovi", nome);
	for (int i = 64; i < 96; i++) CHECK((oam[i * 4] & 0x300) == 0x200, "%s: sprite temporaneo %d non nascosto", nome, i);
	/* sprite: nel primo frame quelli vecchi sono quasi al loro posto, nell'ultimo quelli nuovi sono dove devono */
	Fotogramma *u = &FR[TR_FRAME];
	for (int i = 0; i < TR_SPRITE; i++) {
		unsigned short a0 = oam_b[i * 4], a1 = oam_b[i * 4 + 1];
		int x = a1 & 0x1FF; if (x >= 256) x -= 512;
		int vis = (a0 & 0x300) != 0x200;
		unsigned short b0 = u->oam[(64 + i) * 4], b1 = u->oam[(64 + i) * 4 + 1];
		int bx = b1 & 0x1FF; if (bx >= 256) bx -= 512;
		int bvis = (b0 & 0x300) != 0x200;
		if (vis && x > -32 && x < 240) CHECK(bvis && bx == x, "%s: sprite nuovo %d a x=%d invece di %d", nome, i, bvis ? bx : -999, x);
		unsigned short c0 = u->oam[i * 4];
		CHECK((c0 & 0x300) == 0x200, "%s: sprite vecchio %d ancora visibile alla fine", nome, i);
	}
	int sv = 0, sn = 0;
	for (int i = 0; i < TR_SPRITE; i++) { if ((oam_vecchio[i * 4] & 0x300) != 0x200) sv++; if ((oam_b[i * 4] & 0x300) != 0x200) sn++; }
	printf("  %-28s dir %+d  frame %d  sprite vecchi %d nuovi %d\n", nome, dir, nFR, sv, sn);
}

int main(void) {
	mmap((void *)0x04000000, 0x1000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	mmap((void *)0x05000000, 0x1000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	mmap((void *)0x06000000, 0x20000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	mmap((void *)0x07000000, 0x1000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	ui_init(); sprite_nascondi_tutti(); rng_seed(99);
	/* direzioni */
	CHECK(direzione_scorrimento(-1, 0) == 0, "primo disegno");
	CHECK(direzione_scorrimento(2, 2) == 0, "stessa schermata");
	CHECK(direzione_scorrimento(2, 9) == 0 && direzione_scorrimento(9, 2) == 0, "pausa/conferma senza scorrimento");
	CHECK(direzione_scorrimento(0, 1) == 1 && direzione_scorrimento(1, 0) == -1, "titolo/codex");
	CHECK(direzione_scorrimento(0, 2) == 1, "titolo -> gioco");
	CHECK(direzione_scorrimento(2, 3) == 1 && direzione_scorrimento(3, 2) == -1, "dadi/carte");
	CHECK(direzione_scorrimento(3, 4) == 1 && direzione_scorrimento(4, 3) == -1, "carte/ciclo");
	CHECK(direzione_scorrimento(2, 6) == 1 && direzione_scorrimento(6, 2) == 1, "fine partita");
	printf("scenari:\n");
	scenario("titolo -> codex", stato_titolo, stato_codex, +1);
	scenario("codex -> titolo", stato_codex, stato_titolo, -1);
	scenario("titolo -> gioco (dadi)", stato_titolo, stato_dadi, +1);
	scenario("dadi -> carte", stato_dadi, stato_carte, +1);
	scenario("carte -> dadi", stato_carte, stato_dadi, -1);
	scenario("carte -> ciclo", stato_carte, stato_ciclo, +1);
	scenario("ciclo -> carte", stato_ciclo, stato_carte, -1);
	scenario("dadi -> fine partita", stato_dadi, stato_fine, +1);
	scenario("fine partita -> dadi", stato_fine, stato_dadi, +1);
	printf("%d controlli, %d falliti\n", totale, fails);
	return fails != 0;
}
