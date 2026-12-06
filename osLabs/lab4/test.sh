#!/bin/bash
set -u
MOD=tsulab
KO=./tsulab.ko
P=0; F=0

ok()  { echo "PASS: $1"; P=$((P+1)); }
bad() { echo "FAIL: $1"; F=$((F+1)); }

[ "$(id -u)" -eq 0 ] || { echo "запусти от root"; exit 1; }
[ -f "$KO" ] || { echo "нет $KO"; exit 1; }

rmmod $MOD 2>/dev/null
dmesg -C >/dev/null 2>&1 || true

T0=$(date +%s%N)
insmod $KO || bad "insmod"
T1=$(date +%s%N)
[ $(( (T1-T0)/1000000 )) -lt 2000 ] && ok "insmod не ждёт" || bad "insmod ждёт работы"

sleep 3
dmesg | grep -q "Welcome to the Tomsk" && ok "приветствие" || bad "нет приветствия"
[ "$(dmesg | grep -c stage)" -gt 0 ] && ok "этапы идут" || bad "этапов нет"

for i in $(seq 1 20); do
    [ "$(dmesg | grep -c 'finished')" -ge 5 ] && break
    sleep 1
done
[ "$(dmesg | grep -c 'finished')" -ge 5 ] && ok "все работы закончены" || bad "не работы закончены"

rmmod $MOD || bad "rmmod"
[ "$(dmesg | grep -c 'work .* done')" -ge 5 ] && ok "отчёт в exit" || bad "нет отчёта"
dmesg | grep -q "forever" && ok "прощание" || bad "нет прощания"
! lsmod | grep -q "^$MOD " && ok "выгружен" || bad "остался в lsmod"

echo "PASS=$P FAIL=$F"
[ $F -eq 0 ]