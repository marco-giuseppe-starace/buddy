#!/bin/bash
set -euo pipefail
T=$(cd "$(dirname "$0")/.." && pwd); P=$T/zh960; Q=$T/finale
K=/opt/zl10/linux; O=/opt/zl10/out; mkdir -p $O
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
D=$K/arch/arm/boot/dts/mediatek
cp $Q/mt6582-zl10.dts $D/; sed 's/\r$//' $Q/init > $O/init; sed 's/\r$//' $Q/initramfs.list > $O/initramfs.list
grep -q mt6582-zl10 $D/Makefile || echo 'dtb-$(CONFIG_ARCH_MEDIATEK) += mt6582-zl10.dtb' >> $D/Makefile
sed 's/\r$//' $P/kernel/files/phy-mt6582-usb.c > $K/drivers/phy/mediatek/phy-mt6582-usb.c
grep -q PHY_MT6582_USB $K/drivers/phy/mediatek/Makefile || echo 'obj-$(CONFIG_PHY_MT6582_USB) += phy-mt6582-usb.o' >> $K/drivers/phy/mediatek/Makefile
grep -q PHY_MT6582_USB $K/drivers/phy/mediatek/Kconfig || printf '\nconfig PHY_MT6582_USB\n\ttristate "MediaTek MT6582 USB2 PHY"\n\tdepends on OF && HAS_IOMEM\n\tselect GENERIC_PHY\n' >> $K/drivers/phy/mediatek/Kconfig
grep -q '"mediatek,mt6582") ||' $K/arch/arm/mach-mediatek/mediatek.c || sed 's/\r$//' $P/kernel/patches/0008-*.patch | git -C $K apply -
cp $T/prova5/gsl1680-zl10.fw $O/
grep -q mt6582-pwrap $K/drivers/soc/mediatek/mtk-pmic-wrap.c || sed 's/\r$//' $P/kernel/patches/0005-*.patch | git -C $K apply -
grep -q silead_ts_poll_work $K/drivers/input/touchscreen/silead.c || sed 's/\r$//' $P/kernel/patches/0006-*.patch | git -C $K apply -
sed 's/\r$//' $P/kernel/files/clk-mt6582-gates.c > $K/drivers/clk/mediatek/clk-mt6582-gates.c
sed 's/\r$//' $P/kernel/files/mt6582-conn-pd.c > $K/drivers/pmdomain/mediatek/mt6582-conn-pd.c
sed 's/\r$//' $P/kernel/files/include/mediatek,mt6582-clk.h > $K/include/dt-bindings/clock/mediatek,mt6582-clk.h
sed 's/\r$//' $P/kernel/files/mt6323-charger.c > $K/drivers/soc/mediatek/mt6323-charger.c
# ZL10: nessun termistore (12-14 mV anche in Android, che dichiara 25 C fissi): sotto 50 mV = non misurata
sed -i 's/if (mv <= 0 || mv >= RBAT_PULL_UP_MV)/if (mv < 50 || mv >= RBAT_PULL_UP_MV)/' $K/drivers/soc/mediatek/mt6323-charger.c
grep -q 'mv < 50 ||' $K/drivers/soc/mediatek/mt6323-charger.c
grep -q mt6323-charger $K/drivers/soc/mediatek/Makefile || echo 'obj-$(CONFIG_POWER_SUPPLY) += mt6323-charger.o' >> $K/drivers/soc/mediatek/Makefile
grep -q '"mt6323-charger"' $K/drivers/mfd/mt6397-core.c || python3 -I - $K/drivers/mfd/mt6397-core.c <<'PY'
import sys
p=sys.argv[1]; s=open(p).read()
a=s.index("mt6323_noirq_devs[] = {"); b=s.index("\n};",a)
s=s[:b]+'\n\t{\n\t\t.name = "mt6323-charger",\n\t\t.of_compatible = "jlinksz,mt6323-charger",\n\t},'+s[b:]
open(p,"w").write(s)
PY
grep -q 'ZH960' $K/drivers/mmc/host/mtk-sd.c || sed 's/\r$//' $P/kernel/patches/0003-*.patch | git -C $K apply -
sed -i '/ZL10: sola lettura/d' $K/drivers/mmc/core/block.c   # ora la memoria si puo' scrivere
grep -q year-base-1968 $K/drivers/rtc/rtc-mt6397.c || sed 's/\r$//' $P/kernel/patches/0007-*.patch | git -C $K apply -
sed 's/\r$//' $P/kernel/files/mt6582-bls-backlight.c > $K/drivers/video/backlight/mt6582-bls-backlight.c
grep -q mt6582-bls $K/drivers/video/backlight/Makefile || echo 'obj-$(CONFIG_BACKLIGHT_CLASS_DEVICE) += mt6582-bls-backlight.o' >> $K/drivers/video/backlight/Makefile
cd $K
make -s multi_v7_defconfig
# solo MediaTek, niente moduli
sed -i -E '/^CONFIG_(ARCH_MEDIATEK|ARCH_MULTI_V7|ARCH_MULTI_V6_V7|ARCH_MULTIPLATFORM)=/!{/^CONFIG_(ARCH|MACH|SOC)_[A-Z0-9_]+=y/d}; /=m$/d' .config
C="scripts/config --file .config"
$C -e ARCH_MEDIATEK -e MODULES -e MODULE_UNLOAD -e MMC -e MMC_BLOCK -e MMC_MTK -e EXT4_FS -e BLK_DEV_LOOP -e MSDOS_PARTITION -d MTD -d ATA -d SCSI -d SOUND -e WIRELESS -e CFG80211 -d CFG80211_REQUIRE_SIGNED_REGDB -e WLAN -e MT6582_CONN_PM_DOMAIN -e POWER_SUPPLY -e PM -e NETDEVICES -d MEDIA_SUPPORT -d PCI -d NFS_FS \
 -e ARM_APPENDED_DTB -d ARM_ATAG_DTB_COMPAT -e DEVMEM -d STRICT_DEVMEM -e DEVTMPFS -e BLK_DEV_INITRD -e BINFMT_SCRIPT \
 -e USB -e USB_SUPPORT -e USB_MUSB_HDRC -e USB_MUSB_MEDIATEK -e PHY_MT6582_USB -e USB_ROLE_SWITCH -e USB_GADGET -e USB_MUSB_GADGET -e NOP_USB_XCEIV \
 -d USB_ETH -e USB_G_SERIAL -e TTY -e NET -e INET -e UNIX98_PTYS \
 -e DRM -e DRM_SIMPLEDRM -e DRM_FBDEV_EMULATION -e SYSFB -e FB -e FRAMEBUFFER_CONSOLE -e VT -e VT_CONSOLE -e FONTS -e FONT_TER16x32 -d FONT_8x8 -d FONT_8x16 \
 -e RTC_CLASS -e RTC_DRV_MT6397 -e POWER_RESET_MT6323 -e EXT4_FS_POSIX_ACL -e PARTITION_ADVANCED -e CMDLINE_PARTITION -e BACKLIGHT_CLASS_DEVICE -e WATCHDOG -e MEDIATEK_WATCHDOG -d WATCHDOG_HANDLE_BOOT_ENABLED -e SOFTLOCKUP_DETECTOR -e DEBUG_KERNEL \
 -e COMMON_CLK_MT6582_GATES -e MTK_PMIC_WRAP -e MFD_MT6397 -e REGULATOR -e REGULATOR_MT6323 -e I2C -e I2C_CHARDEV -e I2C_MT65XX \
 -e INPUT -e INPUT_EVDEV -e INPUT_TOUCHSCREEN -e TOUCHSCREEN_SILEAD -e GPIO_GENERIC_PLATFORM -e FW_LOADER -e DEBUG_FS \
 --set-str INITRAMFS_SOURCE $O/initramfs.list
make -s olddefconfig
grep -E '^CONFIG_(ARCH_MEDIATEK|MMC|PHY_MT6582_USB|USB_MUSB_MEDIATEK|USB_MUSB_GADGET|USB_G_SERIAL|DRM_SIMPLEDRM|FRAMEBUFFER_CONSOLE|FONT_TER16x32|MEDIATEK_WATCHDOG|ARM_APPENDED_DTB|MTK_TIMER|ARM_ARCH_TIMER|DEVMEM|MODULES|COMMON_CLK_MT6582_GATES|MTK_PMIC_WRAP|REGULATOR_MT6323|I2C_MT65XX|TOUCHSCREEN_SILEAD|CFG80211|MT6582_CONN_PM_DOMAIN|POWER_SUPPLY|MMC|MMC_BLOCK|MMC_MTK|EXT4_FS|MSDOS_PARTITION)=' .config
fallito(){ grep -nE '(error|Error)' $1 | head; tail -15 $1; exit 1; }
nice -n 19 make -j6 vmlinux modules mediatek/mt6582-zl10.dtb > $O/kbuild.log 2>&1 || fallito $O/kbuild.log
W=/opt/zl10/connsys; rm -rf $W; mkdir -p $W; rsync -a $P/connsys/ $W/; find $W -type f \( -name '*.[ch]' -o -name Kbuild -o -name Makefile \) -exec sed -i 's/\r$//' {} +
nice -n 19 make -j6 -C $W KDIR=$K EXTRA_SYMS= > $O/connsys.log 2>&1 || fallito $O/connsys.log
L=$W/tools/launcher; arm-linux-gnueabihf-gcc -static -O2 -w -I$L -o $O/mtk_stp_launcher $L/stp_uart_launcher.c -lpthread
R=$O/radice; rm -rf $R; mkdir -p $R/root/connsys $R/system/etc/firmware $R/lib/firmware $R/etc/firmware/nvram
cp -a /opt/zl10/apk/r/{lib,usr,sbin} $R/ 2>/dev/null; rm -rf $R/lib/apk $R/usr/share $R/usr/lib/engines-3 $R/usr/lib/ossl-modules
find $W -name '*.ko' ! -name '*fm*' ! -name '*gps*' -exec cp {} $R/root/connsys/ \;
arm-linux-gnueabihf-strip --strip-debug $R/root/connsys/*.ko; arm-linux-gnueabihf-strip $O/mtk_stp_launcher; cp $O/mtk_stp_launcher $R/root/connsys/
F=$T/dal-tablet/firmware; cp $F/WIFI_RAM_CODE* $R/lib/firmware/; cp $F/WMT_SOC.cfg $F/mt6572_82_patch_e1_* $R/system/etc/firmware/
for i in 0 1; do cp $F/mt6572_82_patch_e1_${i}_hdr.bin $R/system/etc/firmware/ROMv1_patch_${i}_hdr.bin; done
scripts/config --file .config --set-str INITRAMFS_SOURCE "$O/initramfs.list" --set-val INITRAMFS_ROOT_UID 0 --set-val INITRAMFS_ROOT_GID 0 -e KERNEL_XZ -d KERNEL_GZIP
make -s olddefconfig; ls -l $R/root/connsys; du -sh $R
nice -n 19 make -j6 zImage >> $O/kbuild.log 2>&1 || fallito $O/kbuild.log
cat arch/arm/boot/zImage $D/mt6582-zl10.dtb > $O/zImage-dtb
printf '' | cpio -o -H newc --quiet | gzip -9 > $O/rd.gz
python3 -I $P/scripts/mtk_wrap.py $O/zImage-dtb $O/kernel.mtk KERNEL
for S in RECOVERY ROOTFS; do python3 -I $P/scripts/mtk_wrap.py $O/rd.gz $O/rd.mtk $S
python3 -I $P/scripts/pack_bootimg.py $O/kernel.mtk $O/rd.mtk $O/finale_$S.img 0x10008000 0x14000000 0x10f00000 0x10000100; done
ls -l $O/finale_*.img; cp $O/finale_*.img $Q/; [ $(stat -c%s $O/finale_RECOVERY.img) -lt 16777216 ]
