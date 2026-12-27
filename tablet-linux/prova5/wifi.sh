#!/bin/sh
# Accende CONSYS e il Wi-Fi. Registro: /tmp/wifi.log, dmesg
cd /root/connsys || exit 1
for m in mtk_btif_drv mtk_stp_wmt_soc mtk_stp_bt_soc; do lsmod | grep -q "^$m " || insmod $m.ko || exit 1; done
[ -c /dev/stpwmt ] || mknod /dev/stpwmt c 190 0
pidof mtk_stp_launcher >/dev/null || { ./mtk_stp_launcher -m 3 -p /system/etc/firmware/ >/tmp/launcher.log 2>&1 & sleep 3; }
echo '0 0' > /proc/driver/wmt_dbg
for m in mtk_wmt_wifi_soc wlan_gen2; do lsmod | grep -q "^$m " || insmod $m.ko || exit 1; done
[ -c /dev/wmtWifi ] || mknod /dev/wmtWifi c 155 0
echo 1 > /dev/wmtWifi
i=0; while [ $i -lt 20 ] && [ ! -d /sys/class/net/wlan0 ]; do sleep 1; i=$((i+1)); done
[ -d /sys/class/net/wlan0 ] && echo "WLAN0 PRONTA $(cat /sys/class/net/wlan0/address)" || echo "WLAN0 NON COMPARSA"
