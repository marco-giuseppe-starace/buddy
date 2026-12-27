#!/bin/bash
# Moduli audio per il kernel gia' installato: niente da riscrivere nel boot. Lavora su una copia dei sorgenti.
set -eo pipefail
cd "$(dirname "$0")"; Q=$PWD; A=/opt/zl10/audio; export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
[ -d $A/linux ] || { mkdir -p $A; cp -a /opt/zl10/linux $A/; }
cd $A/linux
# la ricerca veloce dei comandi richiede XARRAY_MULTI, che nel kernel installato manca
sed -i '/^config SND_CTL_FAST_LOOKUP/,/^config /{s/default y/default n/;/select XARRAY_MULTI/d;s/bool "Fast lookup.*/bool/}' sound/core/Kconfig
scripts/config --file .config -m SOUND -m SND -d SND_DRIVERS -d SND_USB -d SND_ARM -d SND_SOC -d SND_SPI -d SND_CTL_FAST_LOOKUP -d XARRAY_MULTI -m SND_PCM_OSS -d SND_MIXER_OSS -e SND_PCM_OSS_PLUGINS
make -s olddefconfig; ! grep -E '^CONFIG_(XARRAY_MULTI|SND_CTL_FAST_LOOKUP)=y' .config
make -s modules_prepare; make -s -j6 M=sound modules
mkdir -p $A/m; cp $Q/zl10-*.c $Q/Makefile $A/m/
make -s -j6 M=$A/m KBUILD_EXTRA_SYMBOLS=$PWD/sound/Module.symvers modules
mkdir -p $Q/moduli; cp sound/soundcore.ko sound/core/{snd,snd-timer,snd-pcm}.ko sound/core/oss/snd-pcm-oss.ko $A/m/zl10-*.ko $Q/moduli/
arm-linux-gnueabihf-strip --strip-debug $Q/moduli/*.ko
arm-linux-gnueabihf-gcc -static -O2 -o $Q/moduli/dsp $Q/dsp.c; ls -l $Q/moduli; modinfo -F vermagic $Q/moduli/zl10-audio.ko
