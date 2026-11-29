#include <stdio.h>
#include <sys/mman.h>
#include "audio.h"
const unsigned char musica_bin[4]={0}; const unsigned char musica_basso_bin[4]={0}; const unsigned char lofi_bin[4]={0}; const unsigned char lofi_basso_bin[4]={0};
#define R32(a) (*(volatile unsigned int*)(a))
int main(void){
 if(mmap((void*)0x04000000,0x1000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0)==MAP_FAILED)return 1;
 au_init(); au_musica();
 printf("H=%04X T0=%04X/%04X T1=%04X dma2=%08X\n",RG16(0x04000082),RG16(0x04000100),RG16(0x04000102),RG16(0x04000106),R32(0x040000D0));
 for(int id=0;id<N_CAMPIONI;id++){
  RG16(0x04000104)=1000; au_campione(id);
  RG16(0x04000104)=1000+CAMP_LEN[id]-1; au_aggiorna(); int a=au_cm_len>0;
  RG16(0x04000104)=1000+CAMP_LEN[id]; au_aggiorna(); int b=au_cm_len==0&&R32(0x040000C4)==0;
  printf("effetto %d: in corso=%d fermo=%d  timer0 ancora attivo=%d dma2 ancora attivo=%d\n",id,a,b,RG16(0x04000102)==0x80,R32(0x040000D0)==0xB6400000u);
 }
 /* wrap del timer 1 a 16 bit durante un effetto */
 RG16(0x04000104)=65500; au_campione(1); RG16(0x04000104)=(unsigned short)(65500+CAMP_LEN[1]); au_aggiorna(); printf("wrap timer: fermo=%d\n",au_cm_len==0);
 /* musica: wrap a fine brano */
 au_musica(); RG16(0x04000104)=0; au_mus_tick=0; au_mus_pos=0;
 int vol=0; unsigned t=0;
 while(t<(unsigned)MUS_LEN-300){t+=274;RG16(0x04000104)=(unsigned short)t;au_musica_aggiorna();}
 printf("prima del fine: pos=%d dma src=%p\n",au_mus_pos,(void*)(unsigned long)R32(0x040000C8));
 t+=274;RG16(0x04000104)=(unsigned short)t;au_musica_aggiorna();
 printf("dopo il fine: pos=%d (atteso %d) src offset=%u dma2=%08X\n",au_mus_pos,(int)(t-MUS_LEN),(unsigned)(R32(0x040000C8)-(unsigned)(unsigned long)musica_bin),R32(0x040000D0));
 /* volumi */
 for(int v=0;v<=4;v++){ au_set_effetti(v); au_set_musica(v);
  au_campione(0); int eff_on=R32(0x040000C4)==0xB6400000u; unsigned src=R32(0x040000BC);
  int ok_src=(v==0)||(src==(unsigned)(unsigned long)CAMP_DATI[4-v][0]);
  printf("vol %d: psg=%04X cnt=%04X dma2=%08X eff_on=%d src_ok=%d\n",v,RG16(0x04000080),RG16(0x04000082),R32(0x040000D0),eff_on,ok_src);
  au_campione_stop();
 }
 au_set_musica(3); au_mus_pos=1001; au_set_musica(2); printf("cambio 3->2: pos %d src off %u (base basso=%d)\n",au_mus_pos,(unsigned)(R32(0x040000C8)-(unsigned)(unsigned long)musica_basso_bin),R32(0x040000C8)>=(unsigned)(unsigned long)musica_basso_bin&&R32(0x040000C8)<(unsigned)(unsigned long)musica_basso_bin+4);
 au_set_musica(0); au_set_musica(3); printf("0->3 dma2 %08X\n",R32(0x040000D0));
 /* selettore brano: lofi parte da 0, usa la sua lunghezza e le sue copie, e torna indietro */
 au_set_musica(3); au_set_brano(1);
 printf("brano lofi: pos %d len %d src lofi=%d dma2 %08X\n",au_mus_pos,au_mus_len(),R32(0x040000C8)==(unsigned)(unsigned long)lofi_bin,R32(0x040000D0));
 au_set_musica(2); printf("lofi vol2: src basso=%d\n",R32(0x040000C8)>=(unsigned)(unsigned long)lofi_basso_bin&&R32(0x040000C8)<(unsigned)(unsigned long)lofi_basso_bin+4096);
 au_set_musica(3); au_mus_pos=LOFI_LEN-10; { unsigned short t=AU_TICK(); (void)t; } RG16(0x04000104)=(unsigned short)(RG16(0x04000104)+300); au_musica_aggiorna();
 printf("fine lofi: pos %d (<300 atteso) src lofi=%d\n",au_mus_pos,R32(0x040000C8)>=(unsigned)(unsigned long)lofi_bin&&R32(0x040000C8)<(unsigned)(unsigned long)lofi_bin+4096);
 au_set_brano(0); printf("ritorno originale: pos %d len %d src orig=%d\n",au_mus_pos,au_mus_len(),R32(0x040000C8)==(unsigned)(unsigned long)musica_bin);
 return 0;}
