// 1080 Snowboarding host functions (the generator's stubs) for
// the 3DS: the desktop's src/game/recomp_api.cpp without its launcher, UI and
// configuration behind them.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>

#include "recomp.h"
#include "librecomp/helpers.hpp"
#include "librecomp/overlays.hpp"
#include "librecomp/addresses.hpp"
#include "librecomp/game.hpp"
#include "ultramodern/ultramodern.hpp"

namespace recomp {
    void do_rom_read(uint8_t* rdram, gpr ram_address, uint32_t physical_addr, size_t num_bytes);
    void do_rom_pio(uint8_t* rdram, gpr ram_address, uint32_t physical_addr);
}

extern "C" void recomp_syscall_handler(uint8_t*, recomp_context*, int32_t) {}
extern "C" void _osInvalICache(uint8_t*, recomp_context*) {}
extern "C" void _osMapTLBRdb(uint8_t*, recomp_context*) {}
extern "C" void _osWritebackDCache(uint8_t*, recomp_context*) {}
extern "C" void ___osProbeTLB(uint8_t*, recomp_context*) {}
extern "C" void ___osGetCause(uint8_t*, recomp_context*) {}
extern "C" void __osGetCause_recomp(uint8_t*, recomp_context*) {}
extern "C" void ___osDispatchThread(uint8_t*, recomp_context*) {}
extern "C" void __osContDataCrc_recomp(uint8_t*, recomp_context*) {}
extern "C" void osPfsInit_recomp(uint8_t*, recomp_context*) {}


extern "C" void recomp_update_inputs(uint8_t*, recomp_context*) {}

extern "C" void recomp_puts(uint8_t* rdram, recomp_context* ctx) {
    PTR(char) cur_str = _arg<0, PTR(char)>(rdram, ctx);
    u32 length = _arg<1, u32>(rdram, ctx);
    for (u32 i = 0; i < length; i++) fputc(MEM_B(i, (gpr)cur_str), stderr);
}

extern "C" void recomp_exit(uint8_t*, recomp_context*) { ultramodern::quit(); }
extern "C" void recomp_error(uint8_t* rdram, recomp_context* ctx) {
    std::string msg = _arg_string<0>(rdram, ctx);
    fprintf(stderr, "recomp_error: %s\n", msg.c_str());
}
extern "C" void recomp_abort(uint8_t* rdram, recomp_context* ctx) {
    std::string msg = _arg_string<0>(rdram, ctx);
    fprintf(stderr, "recomp_abort: %s\n", msg.c_str());
    ultramodern::error_handling::quick_exit(__FILE__, __LINE__, __FUNCTION__);
}

extern "C" void recomp_get_gyro_deltas(uint8_t* rdram, recomp_context* ctx) {
    *_arg<0, float*>(rdram, ctx) = 0.0f; *_arg<1, float*>(rdram, ctx) = 0.0f;
}
extern "C" void recomp_get_mouse_deltas(uint8_t* rdram, recomp_context* ctx) {
    *_arg<0, float*>(rdram, ctx) = 0.0f; *_arg<1, float*>(rdram, ctx) = 0.0f;
}
extern "C" void recomp_powf(uint8_t* rdram, recomp_context* ctx) {
    float a = _arg<0, float>(rdram, ctx);
    _return(ctx, std::pow(a, ctx->f14.fl));
}
extern "C" void recomp_get_target_framerate(uint8_t* rdram, recomp_context* ctx) {
    int frame_divisor = _arg<0, u32>(rdram, ctx);
    _return(ctx, 60 / (frame_divisor ? frame_divisor : 1));
}
extern "C" void recomp_get_window_resolution(uint8_t* rdram, recomp_context* ctx) {
    gpr width_out = _arg<0, PTR(u32)>(rdram, ctx);
    gpr height_out = _arg<1, PTR(u32)>(rdram, ctx);
    MEM_W(0, width_out) = 400u;
    MEM_W(0, height_out) = 240u;
}
// The game's own 4:3 picture (the patches widen nothing).
extern "C" void recomp_get_target_aspect_ratio(uint8_t* rdram, recomp_context* ctx) {
    _return(ctx, _arg<0, float>(rdram, ctx));
}
extern "C" void recomp_set_multiplayer_max_two_players(uint8_t*, recomp_context*) {}
extern "C" void recomp_set_multiplayer_max_four_players(uint8_t*, recomp_context*) {}
extern "C" void recomp_set_singleplayer_mode(uint8_t*, recomp_context*) {}
extern "C" void recomp_get_bgm_volume(uint8_t*, recomp_context* ctx) { _return(ctx, 1.0f); }
extern "C" void recomp_get_sfx_volume(uint8_t*, recomp_context* ctx) { _return(ctx, 1.0f); }
extern "C" void recomp_get_analog_cam_sensitivity(uint8_t*, recomp_context* ctx) { _return<uint32_t>(ctx, 50); }
extern "C" void recomp_time_us(uint8_t*, recomp_context* ctx) {
    _return(ctx, static_cast<u32>(std::chrono::duration_cast<std::chrono::microseconds>(ultramodern::time_since_start()).count()));
}
extern "C" void recomp_load_overlays(uint8_t* rdram, recomp_context* ctx) {
    u32 rom = _arg<0, u32>(rdram, ctx);
    PTR(void) ram = _arg<1, PTR(void)>(rdram, ctx);
    u32 size = _arg<2, u32>(rdram, ctx);
    load_overlays(rom, ram, size);
}
extern "C" void recomp_load_overlays_by_rom(uint8_t* rdram, recomp_context* ctx) {
    u32 rom = _arg<0, u32>(rdram, ctx);
    PTR(void) ram = _arg<1, PTR(void)>(rdram, ctx);
    u32 size = _arg<2, u32>(rdram, ctx);
    load_overlays(rom, ram, size);
}
extern "C" void recomp_high_precision_fb_enabled(uint8_t*, recomp_context* ctx) { _return(ctx, (s32)0); }
extern "C" void recomp_get_resolution_scale(uint8_t*, recomp_context* ctx) { _return(ctx, 1.0f); }
extern "C" void recomp_get_inverted_axes(uint8_t* rdram, recomp_context* ctx) {
    *_arg<0, s32*>(rdram, ctx) = 0; *_arg<1, s32*>(rdram, ctx) = 0;
}
extern "C" void recomp_get_analog_inverted_axes(uint8_t* rdram, recomp_context* ctx) {
    *_arg<0, s32*>(rdram, ctx) = 0; *_arg<1, s32*>(rdram, ctx) = 0;
}
extern "C" void recomp_get_analog_cam_enabled(uint8_t*, recomp_context* ctx) { _return<s32>(ctx, 0); }
extern "C" void recomp_get_right_analog_inputs(uint8_t* rdram, recomp_context* ctx) {
    *_arg<0, float*>(rdram, ctx) = 0.0f; *_arg<1, float*>(rdram, ctx) = 0.0f;
}
extern "C" void recomp_set_right_analog_suppressed(uint8_t*, recomp_context*) {}
extern "C" void recomp_run_ui_callbacks(uint8_t*, recomp_context*) {}


// No rumble motor on a 3DS.
extern "C" void recomp_start_rumble(uint8_t*, recomp_context*) {}
extern "C" void recomp_stop_rumble(uint8_t*, recomp_context*) {}

// sound_list_fix.sh's guard: a voice found cleared in an in-use list as a
// course loads (the freeze it stops). Logged, the first few only.
extern "C" void s1080_list_repaired(uint32_t how, uint32_t voice, uint32_t list) {
    static int logged = 0;
    if (logged < 8) {
        logged++;
        if (how == 2) fprintf(stderr, "s1080: sound list %08x emptied: voice %08x stayed its last entry\n", (unsigned)list, (unsigned)voice);
        else fprintf(stderr, "s1080: sound list %08x: voice %08x was cleared (previous link %08x)\n", (unsigned)list, (unsigned)voice, (unsigned)how);
    }
}
