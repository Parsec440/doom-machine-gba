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
static void dump(const char *n){ char p[200]; sprintf(p,"%s/%s.bin",getenv("D"),n); FILE*f=fopen(p,"wb");
 fwrite((void*)0x05000000,1,0x400,f); fwrite((void*)0x06000000,1,0x18000,f); fwrite((void*)0x07000000,1,0x400,f); fclose(f);}
void VBlankIntrWait(void){}
int main(void){
 mmap((void*)0x04000000,0x1000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0);
 mmap((void*)0x05000000,0x1000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0);
 mmap((void*)0x06000000,0x20000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0);
 mmap((void*)0x07000000,0x1000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0);
 ui_init(); sprite_nascondi_tutti(); rng_seed(7); carica_grafica(); carica_dadi(dadi_tema); dadi_effetto(); carica_tavolo(sfondo);
 nuova_partita(); for(int i=0;i<6;i++) entra_carta(); for(int L=0;L<2;L++){ lingua=L; const char*sf=L?"en_":"it_"; char n[64];
 int troppo=0; for(int p=0;p<N_PAG_GUIDA;p++) for(int k=0;GUIDA[p].r[k];k++){ int w=ui_larghezza(GUIDA[p].r[k],1); if(w>212){troppo++; printf("RIGA LARGA %d (L%d p%d r%d): %s\n",w,L,p,k,GUIDA[p].r[k]);} }
 printf("lingua %d: righe guida troppo larghe: %d\n",L,troppo);
 iniziata=0; codex=0; titolo_voce=4; schermata_precedente=-1; disegna(); sprintf(n,"%stitolo",sf); dump(n);
 opzioni=1; opz_voce=3; dadi_tema=L?4:2; dadi_vetro=L; dadi_effetto(); sfondo=L?2:1; carica_tavolo(sfondo); carica_dadi(dadi_tema); au_vol_mus=2; au_vol_eff=3; schermata_precedente=-1; disegna(); sprintf(n,"%sopzioni",sf); dump(n); opzioni=0; opzioni=1; opz_voce=6; au_brano=1; disegna(); sprintf(n,"%sopzioni_brano",sf); dump(n); au_brano=0; opzioni=0;
 dadi_tema=0; dadi_vetro=0; dadi_effetto(); sfondo=0; carica_tavolo(0); carica_dadi(0);
 for(int p=0;p<N_PAG_GUIDA;p++){ guida=1; guida_pag=p; schermata_precedente=-1; disegna(); sprintf(n,"%sguida%d",sf,p); dump(n);} guida=0;
 nuova_partita(); for(int i=0;i<4;i++) entra_carta(); vista=0; tira(); for(int i=0;i<MAX_DADI;i++) anim_dado[i]=0; schermata_precedente=-1; disegna(); sprintf(n,"%sdadi",sf); dump(n);
 selezionato=1; menu_aperto=1; schermata_precedente=-1; disegna(); sprintf(n,"%sdadimenu",sf); dump(n); menu_aperto=0;
 vista=1; cursore=1; schermata_precedente=-1; disegna(); sprintf(n,"%scarte",sf); dump(n);
 potere=3; sentenza=7; schermata_precedente=-1; disegna(); sprintf(n,"%srisorse",sf); dump(n); potere=10; sentenza=10; schermata_precedente=-1; disegna(); sprintf(n,"%srisorse10",sf); dump(n); potere=0; sentenza=0;
 carta_menu=1; schermata_precedente=-1; disegna(); sprintf(n,"%scartamenu",sf); dump(n); carta_menu=0;
 vedi_ciclo=1; schermata_precedente=-1; disegna(); sprintf(n,"%sciclo",sf); dump(n); vedi_ciclo=0;
 { int sn=n_campo,sc=cursore,scp[MAX_CAMPO],spv[MAX_CAMPO],se[MAX_CAMPO]; for(int i=0;i<MAX_CAMPO;i++){scp[i]=campo[i];spv[i]=pv_campo[i];se[i]=eta_campo[i];}
   int mano[5]={14,12,4,5,3}; n_campo=5; for(int i=0;i<5;i++){campo[i]=mano[i];pv_campo[i]=prendi(mano[i])->pv;eta_campo[i]=i%3;}
   vista=1; for(int cu=0;cu<5;cu++){ cursore=cu; schermata_precedente=-1; disegna(); sprintf(n,"%sciclo_hover%d",sf,cu); dump(n); }
   cursore=0; carta_menu=1; schermata_precedente=-1; disegna(); sprintf(n,"%sciclo_menu",sf); dump(n); carta_menu=0;
   for(int cu=0;cu<5;cu+=2){ cursore=cu; vedi_ciclo=1; schermata_precedente=-1; disegna(); sprintf(n,"%sciclo_esploso%d",sf,cu); dump(n); vedi_ciclo=0; }
   n_campo=sn; cursore=sc; for(int i=0;i<MAX_CAMPO;i++){campo[i]=scp[i];pv_campo[i]=spv[i];eta_campo[i]=se[i];} vista=0; }
 vista=0; pausa=1; voce_pausa=0; schermata_precedente=-1; disegna(); sprintf(n,"%spausa",sf); dump(n); pausa=0;
 conferma=1; schermata_precedente=-1; disegna(); sprintf(n,"%sconferma",sf); dump(n); conferma=0;
 vinto=1; schermata_precedente=-1; disegna(); sprintf(n,"%sfine",sf); dump(n); vinto=0;
 iniziata=0; codex=1; codex_cursore=9; schermata_precedente=-1; disegna(); sprintf(n,"%scodex",sf); dump(n); codex=0;
 }
 return 0;}
