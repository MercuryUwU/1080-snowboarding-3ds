#!/usr/bin/env bash
# Adds rt64-3ds's preemption check (include/rt64_3ds_preempt.h) to the start
# of every recompiled function in build/RecompiledFuncs. Without it, a game
# thread that busy-waits never lets the thread it waits for run: ultramodern
# runs one game thread at a time, and only switches at a libultra call. 1080
# sometimes froze as a race loaded. Run after N64Recomp. Running it twice
# changes nothing.
set -euo pipefail
dir=${1:-build/RecompiledFuncs}
for f in "$dir"/*.c; do
    grep -q "RT64_3DS_PREEMPT_CHECK" "$f" && continue
    perl -0pi -e 's/^(RECOMP_FUNC void \w+\(uint8_t\* RECOMP_RESTRICT rdram, recomp_context\* RECOMP_RESTRICT ctx\) \{\n)/$1    RT64_3DS_PREEMPT_CHECK(rdram)\n/mg' "$f"
done
