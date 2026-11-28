# Verifica sul computer

`./tools/verifica/prova.sh` compila il gioco con `gcc` (stub degli header GBA
in `stub/`), esegue i test di logica (`t.c`), della transizione (`trans.c`) e
dell'audio (`au.c`) e genera screenshot PNG di tutte le schermate in IT/EN
(`shot.c` + `ppu.py`, un piccolo renderer della PPU). Serve Python 3 con Pillow.
Non sostituisce una prova su emulatore o hardware.
