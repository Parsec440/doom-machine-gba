/* Animazioni di colpo e morte delle carte: esegue il vero loop principale
   (game_main) con tasti simulati e controlla che
   - la logica non cambi (PV, campo, danno_previsto) mentre l'animazione gira;
   - l'input resti bloccato per tutta la sua durata e torni subito dopo;
   - gli sprite delle animazioni spariscano alla fine;
   - la durata sia coerente con i suoni S_COLPO e S_CARTA_KO.
   Se la variabile D e' impostata salva anche i fotogrammi (fx_*.bin) per ppu.py. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <sys/mman.h>
#include "audio.h"
#undef SUONA
#define SUONA(s) ((void)0)
#undef CAMPIONE
#define CAMPIONE(i) ((void)(i))
#define main game_main
#include "template.c"
#undef main

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

/* ---- tasti simulati: un "tick" e' un'iterazione del loop principale ---- */
#define MAX_TICK 120
static jmp_buf uscita;
static int tick = 0, tick_max = 0;
static unsigned short script[MAX_TICK + 2];
typedef struct { int pausa, conferma, vista, selezionato, menu, n_campo, pv0, potere, n_dadi, previsto, fx, visibili, sid; } Stato;
static Stato st[MAX_TICK + 2];
static const char *prefisso = 0;
static unsigned long long dump_mask = 0;
#define F(n) (1ull << (n))

void VBlankIntrWait(void) {}
u16 keysDown(void) { return script[tick]; }

static int slot_visibile(int s) {
	return (((volatile unsigned short *)0x07000000)[s * 4] & 0x300) != 0x200;
}
static int fx_visibili(void) {
	int n = 0;
	for (int s = FX_SLOT_SCINTILLE; s <= FX_SLOT_CARTA; s++) n += slot_visibile(s);
	return n;
}

static void dump(const char *nome) {
	const char *d = getenv("D");
	if (!d) return;
	char p[300];
	sprintf(p, "%s/%s.bin", d, nome);
	FILE *f = fopen(p, "wb");
	fwrite((void *)0x05000000, 1, 0x400, f);
	fwrite((void *)0x06000000, 1, 0x18000, f);
	fwrite((void *)0x07000000, 1, 0x400, f);
	fclose(f);
}

void scanKeys(void) {
	tick++;
	Stato *s = &st[tick];
	s->pausa = pausa; s->conferma = conferma; s->vista = vista; s->selezionato = selezionato;
	s->menu = menu_aperto; s->n_campo = n_campo; s->pv0 = n_campo ? pv_campo[0] : -99;
	s->potere = potere; s->n_dadi = n_dadi; s->fx = fx_attivo(); s->visibili = fx_visibili();
	s->sid = schermata_id();
	s->previsto = (n_campo > 0 && !perso) ? danno_previsto() : 0;
	/* durante l'animazione tick-1 e' il fotogramma appena disegnato */
	if (prefisso && s->fx && ((dump_mask >> (tick - 1)) & 1ull)) {
		char n[64];
		sprintf(n, "%s_%02d", prefisso, tick - 1);
		dump(n);
	}
	if (tick >= tick_max) longjmp(uscita, 1);
}

static void prepara(int n_ticks) {
	memset(script, 0, sizeof script);
	memset(st, 0, sizeof st);
	tick = 0;
	tick_max = n_ticks;
}

static void parti(void) {
	if (setjmp(uscita) == 0) game_main();
}

/* un bersaglio solo, con 'pv' PV; il dado 0 vale 4 e riempie l'unica casella */
static void scenario_collider(int pv) {
	nuova_partita();
	n_campo = 2;
	campo[0] = 4; pv_campo[0] = pv; eta_campo[0] = 0;   /* Extinction Collider: 4 o 5 */
	campo[1] = 0; pv_campo[1] = 6; eta_campo[1] = 0;    /* Misery Extractor */
	iniziata = 1; vista = 0; tirato = 1; n_attivi = 5; attacco = 1; bersaglio = 0;
	for (int i = 0; i < MAX_DADI; i++) { stato_dado[i] = 0; anim_dado[i] = 0; dadi[i] = 4; }
	for (int k = 0; k < MAX_CAS; k++) riempita[k] = 0;
	selezionato = 0;
	schermata_precedente = -1;
}

static int somma_fr(const Nota *s, int n) {
	int t = 0;
	for (int i = 0; i < n; i++) t += s[i].fr;
	return t;
}

static void verifica(const char *nome, int dur, int lascia_vinto) {
	/* tick 1: il tasto A mette il dado e fa partire l'animazione.
	   tick 2 .. dur+1: animazione (tasti scartati). tick dur+2: input di nuovo attivo */
	CHECK(st[2].fx);
	int ultimo_fx = 0;
	for (int t = 2; t <= tick_max; t++) if (st[t].fx) ultimo_fx = t;
	CHECK(ultimo_fx == dur);   /* a tick dur l'ultimo fotogramma; a dur+1 e' gia' finita */
	int primo_pausa = 0;
	for (int t = 1; t <= tick_max && !primo_pausa; t++) if (st[t].pausa) primo_pausa = t;
	if (primo_pausa != dur + 3) printf("%s: pausa al tick %d, atteso %d\n", nome, primo_pausa, dur + 3);
	CHECK(primo_pausa == dur + 3);

	for (int t = 3; t <= ultimo_fx; t++) {
		/* logica identica e input ignorato per tutta l'animazione */
		CHECK(st[t].pausa == 0 && st[t].conferma == 0 && st[t].vista == st[2].vista);
		CHECK(st[t].selezionato == st[2].selezionato && st[t].menu == st[2].menu);
		CHECK(st[t].n_campo == st[2].n_campo && st[t].pv0 == st[2].pv0);
		CHECK(st[t].potere == st[2].potere && st[t].n_dadi == st[2].n_dadi);
		CHECK(st[t].previsto == st[2].previsto);
		CHECK(st[t].sid == 2);          /* resta sulla schermata dadi, anche con la partita vinta */
		CHECK(st[t].visibili > 0);      /* qualcosa si vede in ogni fotogramma */
	}
	CHECK(st[ultimo_fx + 1].visibili == 0 && st[tick_max].visibili == 0);
	if (lascia_vinto) { CHECK(vinto); CHECK(st[ultimo_fx + 1].sid == 6); }
	else CHECK(st[ultimo_fx + 1].sid == 2);
}

int main(void) {
	mmap((void *)0x04000000, 0x1000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	mmap((void *)0x05000000, 0x1000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	mmap((void *)0x06000000, 0x20000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	mmap((void *)0x07000000, 0x1000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);

	/* ---- tempi coerenti con i suoni ---- */
	int n_colpo = (int)(sizeof S_COLPO / sizeof S_COLPO[0]), n_ko = (int)(sizeof S_CARTA_KO / sizeof S_CARTA_KO[0]);
	int d_colpo = somma_fr(S_COLPO, n_colpo), d_ko = somma_fr(S_CARTA_KO, n_ko);
	int t_lunga = 0;                      /* inizio della nota lunga acuta di S_CARTA_KO */
	for (int i = 0; i < n_ko && S_CARTA_KO[i].hz != 1047; i++) t_lunga += S_CARTA_KO[i].fr;
	CHECK(S_COLPO[0].rum && S_CARTA_KO[0].rum);       /* entrambi aprono con lo schiocco: flash al fotogramma 0 */
	CHECK(FX_SCATTO == t_lunga);                      /* l'esplosione cade sulla nota lunga */
	CHECK(FX_DUR_COLPO <= d_colpo && FX_DUR_COLPO * 3 >= d_colpo * 2);
	CHECK(FX_DUR_MORTE >= d_ko && FX_DUR_MORTE <= d_ko + 10);
	printf("suoni: colpo %d fr (anim %d), carta KO %d fr (anim %d, esplosione al %d)\n",
	       d_colpo, FX_DUR_COLPO, d_ko, FX_DUR_MORTE, FX_SCATTO);

	/* ---- colpo senza morte ---- */
	scenario_collider(3);
	prepara(FX_DUR_COLPO + 6);
	script[1] = KEY_A;
	for (int t = 2; t <= tick_max; t++) script[t] = KEY_START;
	prefisso = "fx_colpo";
	dump_mask = F(1) | F(2) | F(4) | F(7) | F(11) | F(13);
	parti();
	CHECK(pv_campo[0] == 2 && n_campo == 2);
	verifica("colpo", FX_DUR_COLPO, 0);

	/* ---- morte di una carta ---- */
	scenario_collider(1);
	prepara(FX_DUR_MORTE + 6);
	script[1] = KEY_A;
	for (int t = 2; t <= tick_max; t++) script[t] = KEY_START;
	prefisso = "fx_morte";
	dump_mask = F(1) | F(6) | F(11) | F(12) | F(14) | F(16) | F(18) | F(20) | F(24) | F(28) | F(33) | F(35);
	parti();
	CHECK(n_campo == 1 && campo[0] == 0);             /* la logica ha gia' tolto la carta */
	verifica("morte", FX_DUR_MORTE, 0);

	/* ---- tasti diversi durante l'animazione: nessuno passa ---- */
	scenario_collider(1);
	prepara(FX_DUR_MORTE + 6);
	script[1] = KEY_A;
	{
		static const unsigned short T[] = {KEY_B, KEY_SELECT, KEY_L, KEY_R, KEY_START, KEY_A, KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN};
		for (int t = 2; t <= FX_DUR_MORTE + 1; t++) script[t] = T[t % 10];
	}
	script[FX_DUR_MORTE + 2] = KEY_START;
	prefisso = 0;
	parti();
	{
		int primo = 0;
		for (int t = 1; t <= tick_max && !primo; t++) if (st[t].pausa) primo = t;
		CHECK(primo == FX_DUR_MORTE + 3);
		for (int t = 3; t <= FX_DUR_MORTE + 1; t++) CHECK(!st[t].conferma && st[t].vista == 0 && st[t].selezionato == st[2].selezionato);
	}

	/* ---- ultimo colpo al Nucleo: prima cade, poi la schermata di vittoria ---- */
	nuova_partita();
	n_campo = 1; campo[0] = -1; pv_campo[0] = 1; eta_campo[0] = 0;
	iniziata = 1; vista = 0; tirato = 1; n_attivi = 5; attacco = 1; bersaglio = 0;
	for (int i = 0; i < MAX_DADI; i++) { stato_dado[i] = 0; anim_dado[i] = 0; dadi[i] = 6; }
	for (int k = 0; k < MAX_CAS; k++) riempita[k] = 0;
	selezionato = 0; CHECK(assegna() == 1);
	selezionato = 1; CHECK(assegna() == 1);
	selezionato = 2;
	schermata_precedente = -1;
	prepara(FX_DUR_MORTE + 6);
	script[1] = KEY_A;
	/* START solo durante l'animazione: sulla schermata finale avvierebbe una nuova partita */
	for (int t = 2; t <= FX_DUR_MORTE + 1; t++) script[t] = KEY_START;
	prefisso = 0;
	parti();
	CHECK(vinto && n_campo == 0 && !pausa);
	{
		int ultimo_fx = 0;
		for (int t = 2; t <= tick_max; t++) if (st[t].fx) ultimo_fx = t;
		CHECK(ultimo_fx == FX_DUR_MORTE);
		for (int t = 2; t <= ultimo_fx; t++) CHECK(st[t].sid == 2 && st[t].visibili > 0);
		CHECK(st[ultimo_fx + 1].sid == 6 && st[tick_max].visibili == 0);
	}

	if (fails) printf("%d FALLITI\n", fails);
	else printf("ALL OK (animazioni)\n");
	return fails != 0;
}
