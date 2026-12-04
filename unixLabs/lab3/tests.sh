#!/usr/bin/env bash
set -e

BIN="./task"
DIR="/tmp/task_test"

gcc -Wall -Wextra -pedantic -O2 -o task task.c -lmbedcrypto

rm -rf "$DIR"
mkdir -p "$DIR/sub"
echo "hello" > "$DIR/a.txt"
echo "hello" > "$DIR/b.txt"
echo "hello" > "$DIR/sub/c.txt"
echo "world" > "$DIR/d.txt"

"$BIN" "$DIR"

I1=$(stat -c %i "$DIR/a.txt")
I2=$(stat -c %i "$DIR/b.txt")
I3=$(stat -c %i "$DIR/sub/c.txt")
I4=$(stat -c %i "$DIR/d.txt")

[ "$I1" = "$I2" ] && echo "OK: a и b — один inode" || { echo "FAIL: a и b разные"; exit 1; }
[ "$I1" = "$I3" ] && echo "OK: a и c — один inode" || { echo "FAIL: a и c разные"; exit 1; }
[ "$I1" != "$I4" ] && echo "OK: a и d — разные inode" || { echo "FAIL: a и d один inode"; exit 1; }

N=$(stat -c %h "$DIR/a.txt")
[ "$N" = "3" ] && echo "OK: у a.txt 3 ссылки" || { echo "FAIL: у a.txt $N ссылок"; exit 1; }

[ "$(cat "$DIR/b.txt")" = "hello" ] && echo "OK: содержимое b.txt = hello" || { echo "FAIL: содержимое b.txt"; exit 1; }
