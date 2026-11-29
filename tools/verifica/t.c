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

static void setup(int idx) {
	n_campo = 1; campo[0] = idx; pv_campo[0] = prendi(idx)->pv; eta_campo[0] = 0;
	bersaglio = 0; attacco = 1; tirato = 1; n_attivi = 5;
	for (int k = 0; k < MAX_CAS; k++) riempita[k] = 0;
	for (int i = 0; i < 10; i++) stato_dado[i] = 0;
}
static int metti(int i, int v) { dadi[i] = v; selezionato = i; return assegna(); }

int main(void) {
	int SH = 12, IN = 11;
	/* Soul Harvester: 2 + 3 = 5 */
	setup(SH);
	CHECK(metti(0, 2) == 1); CHECK(metti(1, 3) == 1); CHECK(metti(2, 5) == 3 || pv_campo[0] == 2);
	CHECK(pv_campo[0] == 2 || n_campo == 1);
	/* somma sbagliata: 2 + 3 poi 6 -> rifiutato */
	setup(SH);
	CHECK(metti(0, 2) == 1); CHECK(metti(1, 3) == 1); CHECK(metti(2, 6) == 0); CHECK(stato_dado[2] == 0);
	CHECK(metti(2, 5) == 2); /* ora vale: carta ferita ma non morta (3 PV -> 2) */
	CHECK(pv_campo[0] == 2);
	/* un 6 non puo' essere addendo */
	setup(SH); CHECK(metti(0, 6) == 0);
	/* addendi che superano 6 vengono rifiutati: 5 poi 3 */
	setup(SH); CHECK(metti(0, 5) == 1); CHECK(metti(1, 3) == 0); CHECK(metti(1, 1) == 1); CHECK(metti(2, 6) == 2);
	/* 1+1=2 */
	setup(SH); CHECK(metti(0, 1) == 1); CHECK(metti(1, 1) == 1); CHECK(metti(2, 2) == 2);
	/* annullare libera i dadi */
	setup(SH); metti(0, 2); metti(1, 3); annulla_attacco(); CHECK(stato_dado[0] == 0 && stato_dado[1] == 0);

	/* Impact Nexus: due dadi uguali */
	setup(IN); CHECK(metti(0, 4) == 1); CHECK(metti(1, 5) == 0); CHECK(metti(1, 4) == 2);
	/* danno = carte in gioco: 3 carte, la IN al passo 1 */
	n_campo = 3; campo[0] = IN; campo[1] = 0; campo[2] = 1;
	for (int i = 0; i < 3; i++) { pv_campo[i] = prendi(campo[i])->pv; eta_campo[i] = 0; }
	eta_campo[0] = 1; eta_campo[1] = 0; eta_campo[2] = 0; /* gli altri allo step "nullo" */
	campo[1] = 0; campo[2] = 0; /* Misery Extractor: step 0 nullo */
	pv_giocatore = 20; potere = 0; sentenza = 0; tirato = 0;
	turno_nemici();
	CHECK(ultimo_danno == 3);
	/* morte: Potere -1 (e non sotto zero) */
	potere = 3; n_campo = 1; campo[0] = IN; pv_campo[0] = 0; sconfitta(0); CHECK(potere == 2);
	potere = 0; n_campo = 1; campo[0] = IN; pv_campo[0] = 0; sconfitta(0); CHECK(potere == 0);

	/* Soul Harvester: step 3 (indice 2) blocca un dado per il turno dopo */
	n_dadi = 5; dadi_bloccati = 0; prossimo_blocco = 0;
	prepara_mazzo(); n_campo = 1; campo[0] = SH; pv_campo[0] = 3; eta_campo[0] = 2;
	pv_giocatore = 20; tirato = 1; n_attivi = 5; turno = 3;
	fine_turno();
	CHECK(dadi_bloccati == 1); CHECK(prossimo_blocco == 0); CHECK(dadi_disponibili() == 4);
	tira(); CHECK(n_attivi == 4);
	/* il blocco vale un turno solo */
	fine_turno(); CHECK(dadi_bloccati == 0); tira(); CHECK(n_attivi == 5);
	/* mai meno di un dado */
	n_dadi = 1; dadi_bloccati = 3; CHECK(dadi_disponibili() == 1);

	/* Cerebral Amplifier (idx 7): due dadi uguali */
	setup(7); CHECK(metti(0, 3) == 1); CHECK(metti(1, 5) == 0); CHECK(metti(1, 3) == 2);

	/* ---- Stasis Generator (13) e Hard Cycle Storage (14) ---- */
	CHECK(prendi(13)->cas[1].tipo == '<'); CHECK(prendi(14)->cas[1].tipo == '>');
	/* un 3 e un dado minore di 3 */
	setup(13); CHECK(metti(0, 3) == 1); CHECK(metti(1, 3) == 0); CHECK(metti(1, 2) == 2);
	setup(13); CHECK(metti(0, 1) == 1); CHECK(metti(1, 1) == 0); CHECK(metti(1, 3) == 2);
	setup(13); CHECK(metti(0, 5) == 0); /* 5 non e' ne' 3 ne' <3 */
	/* un 3 e un dado maggiore di 3 */
	setup(14); CHECK(metti(0, 4) == 1); CHECK(metti(1, 3) == 2);
	setup(14); CHECK(metti(0, 3) == 1); CHECK(metti(1, 3) == 0); CHECK(metti(1, 6) == 2);
	setup(14); CHECK(metti(0, 2) == 0);
	/* Stasis step 2 (eta 1): Sentenza <= 6 blocca un dado un turno */
	n_campo = 1; campo[0] = 13; pv_campo[0] = 6; eta_campo[0] = 1;
	n_dadi = 5; prossimo_blocco = 0; sentenza = 6; potere = 0; tirato = 0; pv_giocatore = 20;
	turno_nemici(); CHECK(prossimo_blocco == 1); CHECK(n_dadi == 5);
	/* Sentenza > 6: dado rimosso per sempre, nessun blocco */
	prossimo_blocco = 0; sentenza = 7; turno_nemici(); CHECK(prossimo_blocco == 0); CHECK(n_dadi == 4);
	n_dadi = 1; turno_nemici(); CHECK(n_dadi == 1);
	/* passo nullo (eta 0 e 2) */
	n_dadi = 5; prossimo_blocco = 0; eta_campo[0] = 0; turno_nemici(); CHECK(n_dadi == 5 && prossimo_blocco == 0);
	eta_campo[0] = 2; turno_nemici(); CHECK(n_dadi == 5 && prossimo_blocco == 0);
	eta_campo[0] = 3; sentenza = 7; turno_nemici(); CHECK(n_dadi == 4);

	/* Hard Cycle: Pulse Pool (8) a sx e dx, entrambi allo step "Carica Potere" */
	prepara_mazzo();
	n_campo = 3; campo[0] = 8; campo[1] = 14; campo[2] = 8;
	for (int i = 0; i < 3; i++) { pv_campo[i] = prendi(campo[i])->pv; eta_campo[i] = 1; }
	potere = 0; sentenza = 0; tirato = 1; n_attivi = 5; pv_giocatore = 20; turno = 1; n_dadi = 5;
	turno_nemici();
	CHECK(passi_extra[0] == 1 && passi_extra[1] == 0 && passi_extra[2] == 1);
	CHECK(potere == 4); /* ogni vicina fa 2 volte "Carica Potere" */
	/* l'eta' avanza di 2 per le vicine, di 1 per la Hard Cycle */
	fine_turno();
	CHECK(eta_campo[1] == 3 && eta_campo[2] == 2 && eta_campo[3] == 3);
	/* i passi extra non restano per i turni dopo: nessuna Hard Cycle allo step giusto */
	/* step "Danno 4" della Hard Cycle da sola */
	n_campo = 1; campo[0] = 14; pv_campo[0] = 5; eta_campo[0] = 2; potere = 0; tirato = 0; pv_giocatore = 20;
	turno_nemici(); CHECK(ultimo_danno == 4 && passi_extra[0] == 0);
	/* Pulse Pool vicina allo step 2 -> esegue step 2 (Carica) e 3 (Danno 3) */
	n_campo = 2; campo[0] = 8; campo[1] = 14; pv_campo[0] = 3; pv_campo[1] = 5;
	eta_campo[0] = 2; eta_campo[1] = 1; potere = 0; pv_giocatore = 20;
	turno_nemici(); CHECK(potere == 1 && ultimo_danno == 3);
	/* ai bordi: nessun accesso fuori dal campo */
	n_campo = 1; campo[0] = 14; pv_campo[0] = 5; eta_campo[0] = 1; turno_nemici(); CHECK(passi_extra[0] == 0);
	/* due Hard Cycle vicine non crashano e restano coerenti */
	n_campo = 2; campo[0] = 14; campo[1] = 14; pv_campo[0] = pv_campo[1] = 5; eta_campo[0] = eta_campo[1] = 1;
	pv_giocatore = 20; turno_nemici(); CHECK(passi_extra[0] == 1 && passi_extra[1] == 1);

	/* ---- modalita' difficile: 2 rilanci e 2 ritocchi ---- */
	for (int modo = 0; modo < 2; modo++) {
		difficile = modo; n_dadi = 5; tira();
		int attesi = modo ? 2 : 3;
		CHECK(max_rilanci() == attesi && max_ritocchi() == attesi);
		for (int i = 0; i < 5; i++) { selezionato = i; rilancia(); }
		CHECK(rilanci_usati == attesi);
		tira();
		for (int i = 0; i < 5; i++) { dadi[i] = 3; }
		for (int i = 0; i < 5; i++) { selezionato = i; ritocca(+1); }
		CHECK(ritocchi_usati == attesi);
		/* il menu non offre piu' rilancio/ritocco a limite esaurito */
		selezionato = 4; /* intatto */
		for (int i = 0; i < 5; i++) { rilanciato[i] = 0; ritoccato[i] = 0; }
		rilanci_usati = attesi; ritocchi_usati = attesi; stato_dado[4] = 0; dadi[4] = 3;
		costruisci_menu();
		for (int k = 0; k < n_voci; k++) CHECK(voci[k] != AZX_RILANCIA && voci[k] != AZX_PIU && voci[k] != AZX_MENO);
		rilanci_usati = attesi - 1; ritocchi_usati = attesi - 1; costruisci_menu();
		int ril = 0, piu = 0;
		for (int k = 0; k < n_voci; k++) { if (voci[k] == AZX_RILANCIA) ril = 1; if (voci[k] == AZX_PIU) piu = 1; }
		CHECK(ril && piu);
		/* nuova partita non cambia la modalita' scelta */
		nuova_partita(); CHECK(difficile == modo);
	}
	difficile = 0;
	/* mazzo: 10 carte, 9 distinte dal pool (mai il Core) e il Doom Core ultimo; ripetuto su molti mescolamenti */
	CHECK(N_MAZZO == 10);
	for (int prova = 0; prova < 200; prova++) {
		prepara_mazzo();
		int visto[N_POOL] = {0};
		for (int k = 0; k < N_MAZZO - 1; k++) {
			CHECK(mazzo[k] >= 0 && mazzo[k] < N_POOL);
			if (mazzo[k] >= 0 && mazzo[k] < N_POOL) { CHECK(!visto[mazzo[k]]); visto[mazzo[k]] = 1; }
		}
		CHECK(mazzo[N_MAZZO - 1] == -1);
	}
	/* Potere e Sentenza non superano mai 10 */
	potere = 9; sentenza = 9;
	carica_potere(1); carica_sentenza(1); CHECK(potere == 10 && sentenza == 10);
	carica_potere(1); carica_sentenza(1); CHECK(potere == 10 && sentenza == 10);
	carica_potere(5); carica_sentenza(5); CHECK(potere == 10 && sentenza == 10);
	potere = sentenza = 0;
	/* icone delle azioni: ogni azione ha il suo macro tipo, solo AZ_NULLA e' vuota */
	for (int t = AZ_NULLA; t <= AZ_AVANZA_ADIACENTI; t++)
		CHECK((icona_azione((TipoAzione)t) == IC_NESSUNA) == (t == AZ_NULLA));
	CHECK(icona_azione(AZ_DANNO_FISSO) == IC_DANNO && icona_azione(AZ_DANNO_SX) == IC_DANNO && icona_azione(AZ_DANNO_CARTE) == IC_DANNO);
	CHECK(icona_azione(AZ_RIPARA_SE) == IC_RIPARA && icona_azione(AZ_RIPARA_ADIACENTI) == IC_RIPARA);
	CHECK(icona_azione(AZ_BLOCCA_DADO) == IC_BLOCCO && icona_azione(AZ_RIMUOVI_DADO) == IC_BLOCCO && icona_azione(AZ_LIMITA_DIFESA) == IC_BLOCCO);
	CHECK(icona_azione(AZ_CARICA_POT) == IC_CARICA && icona_azione(AZ_CARICA_SENTENZA) == IC_CARICA && icona_azione(AZ_CARICA_SP) == IC_CARICA);
	/* diagramma del ciclo e descrizioni: stanno negli spazi previsti, in entrambe le lingue */
	for (int L = 0; L < 2; L++) {
		lingua = L;
		for (int k = -1; k < N_POOL; k++) {
			const Carta *cc = prendi(k);
			CHECK(ui_ciclo(10, 135, cc, 0) <= 136);
			for (int s = 0; s < cc->n_az; s++) {
				/* vista dettagliata: testo da x = 35 fino a 180 */
				CHECK(ui_larghezza(azione_desc(cc->az[s]), 1) <= 145);
			}
		}
	}
	lingua = 0;
	/* larghezze UI */
	char b[64]; sprintf(b, "premi A (dadi bloccati: %d)", 1); printf("w premi=%d\n", ui_larghezza(b, 1));
	sprintf(b, "DADI %d (-%d)", 10, 1); printf("w hud=%d\n", ui_larghezza(b, 1));
	printf("w a+b=%d\n", ui_larghezza("a+b", 1));
	printf("w blocca=%d, carte=%d\n", ui_larghezza("Blocca 1 dado (prox turno)", 1), ui_larghezza("Danno = carte in campo", 1));
	printf(fails ? "%d FAILED\n" : "ALL OK\n", fails);
	return fails != 0;
}
