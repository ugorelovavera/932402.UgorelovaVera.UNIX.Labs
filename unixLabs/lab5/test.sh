#!/bin/sh
set -e

sudo insmod zero_blk.ko
lsblk | grep zero_blk

sudo dd if=/dev/zero_blk bs=4096 count=1 2>/dev/null | hexdump -C

sudo dd if=/dev/urandom of=/dev/zero_blk bs=4096 count=1 2>/dev/null
sudo dd if=/dev/zero_blk bs=4096 count=1 2>/dev/null | hexdump -C

sudo rmmod zero_blk