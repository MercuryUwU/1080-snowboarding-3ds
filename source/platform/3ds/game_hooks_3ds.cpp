// The desktop build's optional extras (fog, draw distance, shadows, boards,
// field of view, 2-player flow) hook into the recompiled code through
// recomp/us.toml. On the 3DS they keep the game exactly as on the N64: the
// hooks do nothing and the scales are 1.
#include <cstdint>
#include "recomp.h"

#define NOOP_HOOK(name) extern "C" void name(uint8_t*, recomp_context*) {}
NOOP_HOOK(game_fog_sky_box)
NOOP_HOOK(game_draw_rows)
NOOP_HOOK(game_shadow_direction)
NOOP_HOOK(game_shadow_matrix_built)
NOOP_HOOK(game_shadow_scale)
NOOP_HOOK(game_shadow_alpha)
NOOP_HOOK(game_shadow_draw_begin)
NOOP_HOOK(game_shadow_draw_end)
NOOP_HOOK(game_board_mark_render_mode)
NOOP_HOOK(game_rider_draw_start)
NOOP_HOOK(game_reflection_matrix_built)
NOOP_HOOK(game_reflection_drawn)
NOOP_HOOK(game_trail_render_mode)
NOOP_HOOK(game_board_batch_end)
extern "C" void game_flow_start_mode(recomp_context*) {}
extern "C" void game_fov(recomp_context*) {}
extern "C" float game_far_scale(void) { return 1.0f; }
extern "C" float game_cull_scale(void) { return 1.0f; }

// The words the 6103 IPL3 leaves in RDRAM that the game's checks compare
// (src/game/boot_residue.cpp on the desktop; kseg1_fix.sh points the KSEG1
// reads at this cached view).
extern "C" void game_boot_residue(uint8_t* rdram) {
    *reinterpret_cast<uint32_t*>(rdram + 0x200) = 0xAC290000u;
    *reinterpret_cast<uint32_t*>(rdram + 0x284) = 0x240B17D7u;
}
