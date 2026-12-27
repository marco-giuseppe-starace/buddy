#!/bin/bash
# uso: compila.sh pc|tablet   -> /opt/zl10/app/<quale>/buddy
set -e
cd "$(dirname "$0")"; Q=${1:-pc}; O=/opt/zl10/app/$Q; E=../../esp32/buddy; mkdir -p $O
python3 prepara.py $E/src $O/src
[ -f $O/src/caratteri.h ] || python3 caratteri.py /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf $O/src/caratteri.h
if [ $Q = tablet ]; then CXX=arm-linux-gnueabihf-g++; F="-O3 -mcpu=cortex-a7 -mfpu=neon-vfpv4 -ffast-math -static"; else CXX=g++; F="-O1 -g -fsanitize=address,undefined"; fi
F="$F -std=gnu++17 -Wall -Wno-parentheses -Wno-unused-but-set-variable -Ishim -I. -I$O/src -I$E/.pio/libdeps/buddy/ArduinoJson/src -DTFT_BL=21 -DARDUINOJSON_ENABLE_ARDUINO_STRING=1 -DARDUINOJSON_ENABLE_STD_STRING=0 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DARDUINOJSON_ENABLE_PROGMEM=0"
P=(); for f in $O/src/{main,claude,face,race}.cpp shim/disegno.cpp piattaforma.cpp voce.cpp vista.cpp; do o=$O/$(basename $f .cpp).o; $CXX $F -c $f -o $o & P+=($!); done
for p in ${P[@]}; do wait $p; done
$CXX $F $O/*.o -o $O/buddy; ls -l $O/buddy
