// Force-included into RecompiledFuncs only.
#ifndef S1080_HOST_PROTOS_H
#define S1080_HOST_PROTOS_H
#include "recomp.h"
// sound_list_fix.sh's guard (recomp_api_3ds.cpp): logs a voice it repaired.
// how: 2 = the list emptied after an unlink that changed nothing, else the
// cleared voice's previous link.
void s1080_list_repaired(uint32_t how, uint32_t voice, uint32_t list);
#endif
