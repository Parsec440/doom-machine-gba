/* Simulazione di partite con un bot sulla logica reale di template.c.
   Uso: sim [partite] [difficile 0/1] */
#include "audio.h"
#undef SUONA
#define SUONA(s) ((void)0)
#undef CAMPIONE
#define CAMPIONE(i) ((void)(i))
#define main game_main
#include "template.c"
#undef main

static int livello, riserva, adattivo; /* 0 = casuale, 1 = con ritocchi/rilanci */

static int libero(int d) { return stato_dado[d] == 0; }

/* prova a completare la carta in posizione t; 1 se riuscita */
static int prova_carta(int t) {
	for (int tent = 0; tent < 40; tent++) {
		bersaglio = t; attacco = 1;
		for (int k = 0; k < MAX_CAS; k++) riempita[k] = 0;
		int ord[MAX_DADI], n = 0;
		for (int d = 0; d < n_attivi; d++) if (libero(d)) ord[n++] = d;
		for (int i = n - 1; i > 0; i--) { int j = rng32() % (i + 1); int x = ord[i]; ord[i] = ord[j]; ord[j] = x; }
		for (int i = 0; i < n; i++) {
			selezionato = ord[i];
			int r = assegna();
			if (r == 0 && livello == 1) {
				rilanciato[selezionato] |= 0;
				int pr = rilanci_usati, pt = ritocchi_usati;
				if (rng32() % 2) { ritocca(rng32() % 2 ? 1 : -1); }
				if (ritocchi_usati == pt) rilancia();
				if (rilanci_usati != pr || ritocchi_usati != pt) r = assegna();
			}
			if (r >= 2) return 1; /* carta colpita: ciclo concluso */
			if (!attacco) return 1;
		}
		annulla_attacco();
	}
	return 0;
}

static int migliore_libero(void) {
	int best = -1;
	for (int d = 0; d < n_attivi; d++) if (libero(d) && (best < 0 || dadi[d] > dadi[best])) best = d;
	return best;
}

/* partita con difesa adattiva: difende solo quanto serve contro il danno previsto */
static int gioca_adattivo(void) {
	nuova_partita();
	for (int guardia = 0; guardia < 300 && !vinto && !perso; guardia++) {
		tira();
		int core = -1;
		for (int i = 0; i < n_campo; i++) if (campo[i] == -1) core = i;
		if (core >= 0 && livello == 1) {
			/* contro il Core servono sei: ritocca i 5, rilancia i dadi bassi */
			for (int d = 0; d < n_attivi; d++) if (dadi[d] == 5) { selezionato = d; ritocca(+1); }
			for (int v = 1; v <= 4; v++)
				for (int d = 0; d < n_attivi; d++)
					if (dadi[d] == v && stato_dado[d] == 0 && !ritoccato[d]) { selezionato = d; rilancia(); }
		}
		for (;;) {
			int net = danno_previsto() - difesa_somma();
			int b = migliore_libero();
			if (net > 0 && difesa_conta() < limite_difesa && b >= 0 && n_campo > 0) {
				/* difendi solo se i dadi restanti non bastano comunque ad attaccare */
				selezionato = b; metti_difesa(); continue;
			}
			int fatto = 0;
			int ord[MAX_CAMPO], n = n_campo;
			for (int i = 0; i < n; i++) ord[i] = i;
			for (int i = 0; i < n; i++) if (campo[ord[i]] == -1) { int x = ord[0]; ord[0] = ord[i]; ord[i] = x; }
			for (int i = 0; i < n && !fatto; i++) if (ord[i] < n_campo && prova_carta(ord[i])) fatto = 1;
			if (vinto || !fatto) break;
		}
		if (vinto) break;
		for (;;) {
			int b = migliore_libero();
			if (b < 0 || difesa_conta() >= limite_difesa) break;
			selezionato = b; metti_difesa();
		}
		fine_turno();
	}
	return vinto;
}

static int gioca(void) {
	nuova_partita();
	for (int guardia = 0; guardia < 300 && !vinto && !perso; guardia++) {
		tira();
		/* riserva alla difesa i dadi piu' alti prima di attaccare */
		for (int r = 0; r < riserva && difesa_conta() < limite_difesa; r++) {
			int best = -1;
			for (int d = 0; d < n_attivi; d++) if (libero(d) && (best < 0 || dadi[d] > dadi[best])) best = d;
			if (best < 0) break;
			selezionato = best; metti_difesa();
		}
		int fatto = 1;
		while (fatto && !vinto) {
			fatto = 0;
			/* ordine: prima il Doom Core se presente, poi le altre */
			int ord[MAX_CAMPO], n = n_campo;
			for (int i = 0; i < n; i++) ord[i] = i;
			for (int i = 0; i < n; i++) if (campo[ord[i]] == -1) { int x = ord[0]; ord[0] = ord[i]; ord[i] = x; }
			for (int i = 0; i < n && !fatto; i++) {
				int t = ord[i];
				if (t >= n_campo) continue;
				if (prova_carta(t)) fatto = 1;
			}
		}
		if (vinto) break;
		/* difesa: dadi piu' alti */
		for (;;) {
			int best = -1;
			for (int d = 0; d < n_attivi; d++) if (libero(d) && (best < 0 || dadi[d] > dadi[best])) best = d;
			if (best < 0 || difesa_conta() >= limite_difesa) break;
			selezionato = best; metti_difesa();
		}
		fine_turno();
	}
	return vinto;
}

static int hist[40], core_in[2];
int main(int argc, char **argv) {
	int N = argc > 1 ? atoi(argv[1]) : 5000;
	difficile = argc > 2 ? atoi(argv[2]) : 0;
	adattivo = argc > 3 ? atoi(argv[3]) : 0;
	for (riserva = 0; riserva <= 0; riserva++)
	for (livello = 0; livello < 2; livello++) {
		int v = 0, turni = 0;
		for (int g = 0; g < N; g++) {
			rng_seed(12345u + 7919u * g + 1000003u * livello);
			for (int k = 0; k < 8; k++) rng32();
			int w = adattivo ? gioca_adattivo() : gioca(); if (riserva==0 && livello==1) { hist[turno<39?turno:39]++; if (!w) { int c=0; for(int i=0;i<n_campo;i++) if(campo[i]==-1) c=1; core_in[c]++; } }
			v += w; turni += turno;
		}
		printf("riserva=%d difficile=%d bot=%s: %d/%d vinte = %.1f%%  (turni medi %.1f)\n",
		       riserva, difficile, livello ? "con ritocchi/rilanci" : "casuale", v, N, 100.0 * v / N, (double)turni / N);
	}
	printf("turno finale:"); for (int i=0;i<40;i++) if (hist[i]) printf(" %d:%d", i, hist[i]); printf("\nsconfitte con Core in campo: %d, senza: %d\n", core_in[1], core_in[0]);
	printf("turno finale:"); for (int i=0;i<40;i++) if (hist[i]) printf(" %d:%d", i, hist[i]); printf("\nsconfitte con Core in campo: %d, senza: %d\n", core_in[1], core_in[0]);
	return 0;
}
