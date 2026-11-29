unsigned char musica_bin[65536]; unsigned char musica_basso_bin[65536]; unsigned char lofi_bin[65536]; unsigned char lofi_basso_bin[65536];
void irqInit(void){} void irqEnable(int x){} __attribute__((weak)) void scanKeys(void){} __attribute__((weak)) unsigned keysDown(void){return 0;} unsigned keysHeld(void){return 0;}
