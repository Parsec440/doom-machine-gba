#!/bin/sh
# Verifica sul computer (senza devkitARM): compila il gioco con gcc e stub
# degli header GBA, esegue i test (logica, audio, transizione, animazioni) e
# genera screenshot delle schermate e dei fotogrammi delle animazioni (fx_*).
#   ./tools/verifica/prova.sh            test logica + audio + transizione + screenshot
# Gli screenshot (*.png) finiscono in tools/verifica/out/ (ignorata da git).
set -e
V=$(cd "$(dirname "$0")" && pwd); R=$V/../..; O=$V/out; mkdir -p "$O"
CC="gcc -O1 -w -no-pie -I$V/stub -I$R/source"
$CC -o "$O/t" "$V/t.c" "$V/stubs.c" "$V/vb.c"; D=$O "$O/t" | tail -1
for t in trans; do $CC -o "$O/$t" "$V/$t.c" "$V/stubs.c"; D=$O "$O/$t" | tail -1; done
$CC -o "$O/au" "$V/au.c" && D=$O "$O/au" | tail -1
$CC -o "$O/anim" "$V/anim.c" "$V/stubs.c"; D=$O "$O/anim" | tail -1
$CC -o "$O/shot" "$V/shot.c" "$V/stubs.c"
D=$O "$O/shot" > /dev/null
cd "$O" && python3 "$V/ppu.py" $(ls *.bin | sed 's/\.bin$//') && echo "screenshot in $O"
