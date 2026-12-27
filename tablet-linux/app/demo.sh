#!/bin/sh
# dati finti per provare lo schermo senza PC
( for s in $1; do case $s in
 *) echo "$s" | tr _ ' ' ;; esac; for i in 1 2 3 4; do echo 'S;37;55;42;61;18.4;32;5.1;12;03:20;F:CPU=1240;F:GPU=1500;D:Download=3.2 MB/s;D:Disco C=61%'; sleep 1; done; done; echo "R;${2:--1}"; sleep 1 ) | nc 127.0.0.1 7333
