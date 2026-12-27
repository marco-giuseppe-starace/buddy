#!/bin/sh
# Da eseguire sul tablet in modo soccorso. CANCELLA ANDROID (area dati) e installa Linux in mmcblk0p3.
set -e
P=/dev/mmcblk0p3
[ "$(cat /sys/class/block/mmcblk0p3/start)" = $((0x6B680000/512)) ]
[ "$(cat /sys/class/block/mmcblk0p3/size)" = $((13000*2048)) ]
grep -q ' /radice ' /proc/mounts && exit 1
A=/tmp/a; rm -rf $A; mkdir -p $A; tar xzf /tmp/radice.tar.gz -C $A
mkdir -p $A/dev; mount --bind /dev $A/dev; mount -t proc proc $A/proc
chroot $A /sbin/mke2fs -t ext4 -F -q -L radice -m 1 -E lazy_itable_init=0,lazy_journal_init=0 $P
mount -t ext4 $P /radice; tar xzf /tmp/radice.tar.gz -C /radice; sync
(cd $A && find . -xdev -type f -not -path './dev/*' -not -path './proc/*' -exec sha256sum {} + ) >/tmp/somme
umount /radice; echo 3 > /proc/sys/vm/drop_caches
chroot $A /sbin/e2fsck -fn $P | tail -1
mount -t ext4 -o ro $P /radice; cd /radice; sha256sum -c /tmp/somme | grep -vc ': OK' || true; wc -l < /tmp/somme; cd /; df -h /radice | tail -1; umount /radice
umount $A/proc $A/dev; echo INSTALLATO
