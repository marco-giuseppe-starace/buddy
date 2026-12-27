#!/bin/bash
# Prepara il sistema definitivo (Alpine + app) e lo impacchetta: finale/radice.tar.gz
set -eu
T=$(cd "$(dirname "$0")/.." && pwd); Q=$T/finale; R=/opt/zl10/finale; W=/opt/zl10/out/radice; L=/opt/zl10/connsys
rm -rf $R; cp -a /opt/zl10/apk/sis $R; rm -rf $R/dev $R/run; mkdir -p $R/{dev,run,proc,sys,tmp,etc/zl10,etc/dropbear,etc/wpa_supplicant,root/.ssh,root/connsys,usr/local/bin,system/etc/firmware,lib/firmware,etc/firmware/nvram,var/lib/buddy,var/empty}
mknod $R/dev/null c 1 3; mknod $R/dev/urandom c 1 9
chroot $R /bin/busybox --install -s
chroot $R /sbin/ldconfig 2>/dev/null || true
for f in $Q/file/*; do n=$(basename $f); d=$R/etc/zl10/$n; [ $n = inittab ] && d=$R/etc/inittab; sed 's/\r$//' $f > $d; [ $n = inittab ] || chmod 755 $d; done
date -u +"creato %F %T" > $R/etc/zl10/sistema
find $L -name '*.ko' ! -name '*fm*' ! -name '*gps*' -exec cp {} $R/root/connsys/ \;
arm-linux-gnueabihf-strip --strip-debug $R/root/connsys/*.ko; cp /opt/zl10/out/mtk_stp_launcher $R/root/connsys/
for n in wifi dhcp; do sed 's/\r$//' $T/prova5/$n.sh > $R/root/$n.sh; chmod 755 $R/root/$n.sh; done
F=$T/dal-tablet/firmware; cp $F/WIFI_RAM_CODE* $R/lib/firmware/; cp $F/WMT_SOC.cfg $F/mt6572_82_patch_e1_* $R/system/etc/firmware/
for i in 0 1; do cp $F/mt6572_82_patch_e1_${i}_hdr.bin $R/system/etc/firmware/ROMv1_patch_${i}_hdr.bin; done
cp $T/dal-tablet/nvram/WIFI $R/etc/firmware/nvram/WIFI
install -m755 $T/app/tablet/buddy $R/usr/local/bin/buddy
mkdir -p $R/root/audio; cp $T/suono/moduli/* $R/root/audio/;  cp $T/occhi/zl10-occhi.ko $R/root/audio/; install -m755 $T/occhi/occhi $R/usr/local/bin/occhi; mkdir -p $R/usr/local/share/buddy/voci; cp $T/occhi/facefinder.LICENZA $R/usr/local/share/buddy/; cp $T/suono/voci/pronte/*.raw $R/usr/local/share/buddy/voci/
echo buddy-tablet > $R/etc/hostname; printf '127.0.0.1 localhost buddy-tablet\n' > $R/etc/hosts
echo '/dev/mmcblk0p3 / ext4 rw,noatime 0 1' > $R/etc/fstab
printf 'https://dl-cdn.alpinelinux.org/alpine/v3.22/main\nhttps://dl-cdn.alpinelinux.org/alpine/v3.22/community\n' > $R/etc/apk/repositories
sed -i 's/^root:[^:]*:/root:*:/' $R/etc/shadow; chmod 640 $R/etc/shadow
O='no-port-forwarding,no-agent-forwarding,no-X11-forwarding,no-pty'
{ echo "$O,command=\"exec /usr/local/bin/buddy ponte\" $(tr -d '\r' < $T/chiavi/monitor.pub)"; tr -d '\r' < $T/chiavi/manutenzione.pub; } > $R/root/.ssh/authorized_keys
chown -R 0:0 $R/root $R/etc/zl10 $R/etc/dropbear; chmod 700 $R/root $R/root/.ssh $R/etc/dropbear $R/etc/wpa_supplicant; chmod 600 $R/root/.ssh/authorized_keys
grep -q '^/bin/sh' $R/etc/shells
for c in sbin/init sbin/watchdog sbin/udhcpc usr/sbin/ntpd usr/bin/nc sbin/hwclock sbin/poweroff sbin/insmod usr/bin/dropbearkey sbin/e2fsck usr/sbin/iw sbin/wpa_supplicant usr/sbin/resize2fs; do [ -e $R/$c ] || [ -L $R/$c ] || echo "MANCA $c"; done
for c in "/usr/sbin/dropbear -V" "/sbin/e2fsck -V" "/usr/sbin/iw --version" "/sbin/wpa_supplicant -v" "/sbin/apk --version"; do chroot $R $c 2>&1 | head -1; done
chroot $R /usr/bin/nc 2>&1 | head -2; chroot $R /bin/sh -c 'for f in /etc/zl10/*; do case $f in */sistema);; *) sh -n $f || echo ERRORE $f;; esac; done'
rm -f $R/dev/*
tar -C $R --numeric-owner -czf /opt/zl10/out/radice.tar.gz .; cp /opt/zl10/out/radice.tar.gz $Q/; du -sh $R; ls -l $Q/radice.tar.gz
modinfo $R/root/connsys/wlan_gen2.ko | grep vermagic; cat /opt/zl10/linux/include/config/kernel.release
