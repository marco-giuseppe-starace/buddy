#!/bin/bash
# Tutte le prove sul PC, insieme
export BUDDY_ORA=${BUDDY_ORA:-15}; cd "$(dirname "$0")"; X=/opt/zl10/app/pc/buddy
python3 prova_registro.py $X immagini/registro.png & python3 prova_musica.py $X immagini/musica.png & python3 prova_funzioni.py $X immagini/funzioni.png & python3 prova_retro.py $X immagini/retro.png & python3 prova.py $X immagini 2>&1 | tail -6 & python3 prova_attivita.py $X immagini/attivita.png & python3 prova_tocchi.py $X immagini/tocchi.png & python3 prova_occhi.py $X immagini/occhi.png & python3 prova_bordi.py $X & python3 prova_cura.py $X immagini/cura.png giorno & python3 prova_cura.py $X immagini/notte.png notte & wait
