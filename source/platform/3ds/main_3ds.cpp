// 1080 Snowboarding: Recompiled, Nintendo 3DS entry point (rt64-3ds).
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <dirent.h>
#include <strings.h>

#include <3ds.h>

#include "recomp3ds.h"
#include "game_overlays.h"
#include "librecomp/rsp.hpp"
#include "librecomp/game.hpp"
#include "librecomp/overlays.hpp"
#include "ultramodern/ultra64.h"

extern "C" void recomp_entrypoint(uint8_t* rdram, recomp_context* ctx);
extern RspUcodeFunc aspMain;

namespace {

using namespace recomp3ds;
// A=A  B=B  L=Z  R=R  START=START; C buttons on X/Y/ZL/ZR and the C-Stick,
// the D-pad as the N64's D-pad. (1080: Z/R are the grabs, C buttons the
// camera and the tricks' modifiers.)
const ButtonMap kButtons[] = {
    { KEY_A, N64_A }, { KEY_B, N64_B }, { KEY_L, N64_Z }, { KEY_R, N64_R }, { KEY_START, N64_START },
    { KEY_X, N64_CUP }, { KEY_Y, N64_CLEFT }, { KEY_ZL, N64_CDOWN }, { KEY_ZR, N64_CRIGHT },
    { KEY_DUP, N64_DUP }, { KEY_DDOWN, N64_DDOWN }, { KEY_DLEFT, N64_DLEFT }, { KEY_DRIGHT, N64_DRIGHT },
};

const MenuDefault kDefaults[] = {
    { "separation", 0 },          // 3D off until the player raises the slider row
    { "stick_deadzone", 12 },
    { "cstick_deadzone", 20 },
    { "frame_cap", 2 },           // New 3DS: the interpolated 60 (Old 3DS: the game's own rate)
};

RspUcodeFunc* get_rsp_microcode(const OSTask* task) {
    switch (task->t.type) {
        case M_AUDTASK: return aspMain;
        default:
            fprintf(stderr, "Unknown task: %" PRIu32 "\n", task->t.type);
            return nullptr;
    }
}

std::string get_game_thread_name(const OSThread* t) {
    return "[Game] " + std::to_string(t->id);
}

using rt64_3ds::ProjKind;
using rt64_3ds::StereoClass;
// Every perspective draw is the world; orthographic draws are the HUD.
const rt64_3ds::StereoRule kRules[] = {
    { 0, 0, ProjKind::Perspective, StereoClass::World },
    { 0xFFFFFFFF, 0xFFFFFFFF, ProjKind::Perspective, StereoClass::World },
};

// ---- ROM finder: any 1080 Snowboarding (Japan, USA) dump (z64/v64/n64, any name) in
// the usual folders is copied to sdmc:/3ds/1080Snowboarding/1080snowboarding.n64.us.z64 in
// big-endian order.
const char* kDir = "sdmc:/3ds/1080Snowboarding";
const char* kTarget = "sdmc:/3ds/1080Snowboarding/1080snowboarding.n64.us.z64";

int rom_order(const uint8_t* h) {
    if (h[0] == 0x80 && h[1] == 0x37 && h[2] == 0x12 && h[3] == 0x40) return 0;   // z64
    if (h[0] == 0x37 && h[1] == 0x80 && h[2] == 0x40 && h[3] == 0x12) return 1;   // v64
    if (h[0] == 0x40 && h[1] == 0x12 && h[2] == 0x37 && h[3] == 0x80) return 2;   // n64
    return -1;
}
void to_z64(uint8_t* b, size_t n, int order) {
    if (order == 1) for (size_t i = 0; i + 1 < n; i += 2) std::swap(b[i], b[i + 1]);
    else if (order == 2) for (size_t i = 0; i + 3 < n; i += 4) { std::swap(b[i], b[i + 3]); std::swap(b[i + 1], b[i + 2]); }
}
// Game code NTEA (1080 Snowboarding, Japan/USA), revision 0, 16 MB.
bool is_game(const char* path, int* order_out) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    uint8_t h[0x40];
    bool ok = fread(h, 1, sizeof(h), f) == sizeof(h);
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fclose(f);
    if (!ok || size != 0x1000000) return false;
    int o = rom_order(h);
    if (o < 0) return false;
    to_z64(h, sizeof(h), o);
    if (memcmp(h + 0x3B, "NTEA", 4) != 0 || h[0x3F] != 0) return false;
    *order_out = o;
    return true;
}
bool copy_rom(const char* src, int order) {
    FILE* in = fopen(src, "rb");
    if (!in) return false;
    FILE* out = fopen(kTarget, "wb");
    if (!out) { fclose(in); return false; }
    static uint8_t buf[0x10000];
    size_t n;
    bool ok = true;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        to_z64(buf, n, order);
        if (fwrite(buf, 1, n, out) != n) { ok = false; break; }
    }
    fclose(in); fclose(out);
    if (!ok) remove(kTarget);
    return ok;
}
void find_rom() {
    mkdir("sdmc:/3ds", 0777);
    mkdir(kDir, 0777);
    mkdir("sdmc:/3ds/1080Snowboarding/saves", 0777);
    int order;
    if (is_game(kTarget, &order) && order == 0) return;
    const char* dirs[] = { "sdmc:/3ds/1080Snowboarding", "sdmc:/roms/n64", "sdmc:/roms/N64", "sdmc:/roms",
                           "sdmc:/n64", "sdmc:/N64", "sdmc:/3ds", "sdmc:/" };
    for (const char* d : dirs) {
        DIR* dir = opendir(d);
        if (!dir) continue;
        while (struct dirent* e = readdir(dir)) {
            const char* dot = strrchr(e->d_name, '.');
            if (!dot || (strcasecmp(dot, ".z64") && strcasecmp(dot, ".n64") && strcasecmp(dot, ".v64") && strcasecmp(dot, ".rom") && strcasecmp(dot, ".bin")))
                continue;
            std::string p = std::string(d) + (d[strlen(d) - 1] == '/' ? "" : "/") + e->d_name;
            if (p == kTarget) continue;
            if (is_game(p.c_str(), &order)) {
                closedir(dir);
                if (order == 0 && strcmp(d, kDir) == 0) { rename(p.c_str(), kTarget); return; }
                copy_rom(p.c_str(), order);
                return;
            }
        }
        closedir(dir);
    }
}

}   // namespace

int main(int argc, char** argv) {
    (void)argc; (void)argv;
    find_rom();

    recomp3ds::GameDesc desc{};
    desc.game_id = u8"1080snowboarding.n64.us";
    desc.sd_dir = "1080Snowboarding";
    desc.rom_hint = "Put your 1080 Snowboarding (Japan, USA) ROM\n(.z64/.v64/.n64, any name) in sdmc:/3ds/1080Snowboarding/\nor sdmc:/roms/n64/.";
    recomp::Version::from_string("1.0.0", desc.project_version);
    desc.mods_folder = false;
    desc.entry = recomp::GameEntry{
        .rom_hash = 0x33c24bb288c25aa1ULL,
        .internal_name = "1080 SNOWBOARDING",
        .display_name = "1080 Snowboarding",
        .game_id = u8"1080snowboarding.n64.us",
        .mod_game_id = "1080snowboarding",
        .save_type = recomp::SaveType::AllowAll,
        .thumbnail_bytes = {},
        .is_enabled = false,
        .decompression_routine = nullptr,
        .has_compressed_code = false,
        .entrypoint_address = (gpr)(int32_t)0x80000400,
        .entrypoint = recomp_entrypoint,
    };
    desc.rsp.get_rsp_microcode = get_rsp_microcode;
    desc.register_overlays = game::register_overlays;
    desc.get_game_thread_name = get_game_thread_name;
    desc.rom_room_mb = 12;
    desc.controller_pak = ultramodern::input::Pak::RumblePak;   // as the desktop build reports

    desc.render.game_name = "1080 Snowboarding v0.9";
    desc.panel_color = 0x16304E;
    desc.panel_hint = "L: Z   R: R   X Y ZL ZR: C buttons";
    desc.render.gbi = rt64_3ds::Gbi::F3DEX;     // "F3DEX 1.23" (the console log names it)
    desc.render.vi_width = 320;
    desc.render.vi_height = 240;
    desc.render.rules = kRules;
    desc.render.rule_count = sizeof(kRules) / sizeof(kRules[0]);
    desc.render.unclassified_persp = StereoClass::World;
    desc.render.unclassified_ortho = StereoClass::Hud;
    desc.render.crosshair_row = false;
    desc.render.early_drawn = true;
    desc.render.rect_exact_point = true;
    // The world comes as one task and the HUD as a second that ends the frame.
    desc.render.join_unsynced_lists = true;

    // 1080's audio microcode (nead family, 24 commands, run from IMEM 0x1000)
    // on the CPU (rt64-3ds nead1080/, GPL-2): the recompiled microcode took
    // about a second of CPU per second and held the game at 10 fps. Each
    // command matches the recompiled microcode bit for bit on random lists.
    desc.audio_hle = true;
    desc.audio_hle_family = recomp3ds::AudioHle::Nead1080;
    desc.audio_margin_frames = 4;

    desc.button_map = kButtons;
    desc.button_map_count = sizeof(kButtons) / sizeof(kButtons[0]);
    desc.menu_defaults = kDefaults;
    desc.menu_default_count = sizeof(kDefaults) / sizeof(kDefaults[0]);
    // Touch buttons on the bottom screen (beside SELECT's settings menu).
    static const recomp3ds::TouchButton kTouch[] = {
        { "A", N64_A, N64_A }, { "B", N64_B, N64_B }, { "START", N64_START, N64_START }, { "Z", N64_Z, N64_Z },
        { "R", N64_R, N64_R, true }, { "C-Up", N64_CUP, N64_CUP, true }, { "C-Down", N64_CDOWN, N64_CDOWN, true }, { "C-Left", N64_CLEFT, N64_CLEFT, true },
    };
    recomp3ds::touch_pad_set_buttons(kTouch, sizeof(kTouch) / sizeof(kTouch[0]));
    return recomp3ds::run(desc);
}
