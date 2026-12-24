#!/bin/bash
# The game's security checks read two IPL3 words through KSEG1 (0xA0000200,
# 0xA0000284). On the 3DS rdram + 0x20000000 is not mapped, so read them
# through KSEG0 instead (same physical RDRAM). Run after N64Recomp.
set -e
dir=${1:?usage: kseg1_fix.sh <RecompiledFuncs dir>}
sed -i 's/S32(0XA000 << 16)/S32(0X8000 << 16)/g' "$dir"/funcs_*.c
grep -c "0XA000 << 16" "$dir"/funcs_*.c | grep -v ":0$" && exit 1 || true
