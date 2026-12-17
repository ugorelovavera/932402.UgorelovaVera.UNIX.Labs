#!/bin/bash
set -u
MOD=tsulab
P=0; F=0
ok()  { echo "PASS: $1"; P=$((P+1)); }
bad() { echo "FAIL: $1"; F=$((F+1)); }

[ "$(id -u)" -eq 0 ] || exit 1
rmmod $MOD 2>/dev/null
dmesg -C >/dev/null 2>&1 || true

T0=$(date +%s%N); insmod ./tsulab.ko || bad "insmod"
T1=$(date +%s%N)
[ $(( (T1-T0)/1000000 )) -lt 2000 ] && ok "insmod быстрый" || bad "insmod ждёт"

sleep 1
cat /proc/tsulab | grep -q "id=" && ok "read статус" || bad "read пуст"

for i in $(seq 1 20); do
    [ "$(dmesg | grep -c 'finished')" -ge 5 ] && break
    sleep 1
done
[ "$(dmesg | grep -c 'finished')" -ge 5 ] && ok "5 работ finished" || bad "не все finished"

rmmod $MOD || bad "rmmod"
[ "$(dmesg | grep -c 'work .* done')" -ge 5 ] && ok "отчёт exit" || bad "нет отчёта"
[ ! -e /proc/tsulab ] && ok "proc убран" || bad "proc остался"
! lsmod | grep -q "^$MOD " && ok "выгружен" || bad "в lsmod"

echo "PASS=$P FAIL=$F"
[ $F -eq 0 ]


sudo insmod tsulab.ko
cat /proc/tsulab          # вижу: работы идут, completed растёт
sleep 2
cat /proc/tsulab

dmesg | tail -20