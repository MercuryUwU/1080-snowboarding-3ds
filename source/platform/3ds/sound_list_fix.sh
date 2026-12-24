#!/usr/bin/env bash
# 1080's sound code, on loading a course, moves every voice from its four
# in-use lists to the free lists (bootup_03D178: while the list's last
# entry is not the list itself, unlink it, put it on a free list). Now and
# then a voice there has been cleared (its next link is 0) while still in
# its list: the unlink does nothing, the loop takes the same voice forever,
# and the game freezes as the race loads (about 1 run in 3 in Azahar,
# also seen on hardware). The guard gives such a voice the list as its next
# link first, so the unlink takes it out; if the list's last entry still
# has not changed, the list is emptied. s1080_list_repaired logs each. A cleared voice whose previous link is not an RDRAM address (0 when the whole voice was cleared) empties the list instead.
# Run after N64Recomp (and after preempt_checks.sh or not, either order).
set -euo pipefail
dir=${1:-build/RecompiledFuncs}
f=$(grep -l "^RECOMP_FUNC void bootup_03D178(" "$dir"/*.c)
grep -q "s1080_list_repaired" "$f" && exit 0
perl -0pi -e '
s{(RECOMP_FUNC void bootup_03D178\(.*?)    ctx->r4 = ctx->r16 \| 0;\n    bootup_03D454\(rdram, ctx\);\n(.*?)    after_1:\n}{$1    if (MEM_W(0X0, ctx->r16) == 0) { const uint32_t p = (uint32_t)MEM_W(0X4, ctx->r16); if ((p \& 3) == 0 \&\& (p >> 24) >= 0x80 \&\& (p >> 24) <= 0x81) MEM_W(0X0, ctx->r16) = ctx->r17; else { MEM_W(0X0, ctx->r17) = ctx->r17; MEM_W(0X4, ctx->r17) = ctx->r17; } s1080_list_repaired(p, (uint32_t)ctx->r16, (uint32_t)ctx->r17); }\n    ctx->r4 = ctx->r16 | 0;\n    bootup_03D454(rdram, ctx);\n$2    after_1:\n    if ((uint32_t)MEM_W(0X4, ctx->r17) == (uint32_t)ctx->r16) { MEM_W(0X0, ctx->r17) = ctx->r17; MEM_W(0X4, ctx->r17) = ctx->r17; s1080_list_repaired(2, (uint32_t)ctx->r16, (uint32_t)ctx->r17); }\n}s or die "pattern not found\n";
' "$f"
grep -c "s1080_list_repaired" "$f"
