#!/bin/bash
# modulo + programmi della fotocamera (serve prima suono/compila.sh)
set -e; cd "$(dirname "$0")"; Q=$PWD; M=/opt/zl10/occhi; mkdir -p $M; cp zl10-occhi.c $M/; echo 'obj-m := zl10-occhi.o' > $M/Makefile
make -s -C /opt/zl10/audio/linux ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- M=$M modules 2>&1 | grep -v 'Module.symvers' || true
cp $M/zl10-occhi.ko .; arm-linux-gnueabihf-strip --strip-debug zl10-occhi.ko
[ ! -f occhi.c ] || arm-linux-gnueabihf-g++ -static -O2 -mfpu=neon -Wall -Wno-volatile -Wno-unused -x c++ -o occhi occhi.c -lm; g++ -O2 -Wno-volatile -x c++ -o /opt/zl10/occhi/occhi-pc occhi.c; ls -l zl10-occhi.ko occhi 2>/dev/null
