/* 1080 Snowboarding's audio microcode (the "nead" family, 24 commands) on the
 * CPU, for the 3DS port: the commands that mupen64plus-rsp-hle's generic nead
 * handlers do differently from this build of the microcode are written here
 * from the microcode itself (envelope mixer, filter, zero-order-hold
 * resample, resample's start modes and rounding, mixer and gain rounding,
 * duplicate, the copy command 16), and the rest use mupen64plus-rsp-hle's
 * alist.c. Checked command by command against the recompiled microcode
 * (tools: nead_test.cpp).
 *
 * Based on mupen64plus-rsp-hle (alist_nead.c), GPL-2.0-or-later.
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "alist.h"
#include "arithmetics.h"
#include "common.h"
#include "hle_external.h"
#include "hle_internal.h"
#include "memory.h"

/* Host tests: DMA lengths as librecomp runs them (len + 1 bytes, not rounded up to 8 as the RSP does). */
int nead1080_librecomp_dma = 0;

/* State the microcode keeps in registers between commands. */
static struct {
    uint16_t in, out, count;        /* SETBUFF */
    uint32_t loop;                  /* SETLOOP */
    uint16_t env[8];                /* $v1: volume L (2), R (2), wet (2) */
    uint16_t step_l, step_r, step_w;/* $21, $22, $11 */
    uint16_t filter_count;          /* $15 after a filter setup */
    uint8_t scratch[0x40];          /* DMEM 0xFC0..0xFFF, RDRAM byte order */
} s;

static inline int16_t* smp(struct hle_t* hle, uint16_t dmem) { return (int16_t*)(hle->alist_buffer + ((dmem ^ S16) & 0xffe)); }
static inline int16_t sat16(int64_t v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (int16_t)v; }
/* RSP vmudm: signed x unsigned, the high half. */
static inline int16_t mudm(int16_t a, uint16_t b) { return (int16_t)(((int32_t)a * (int32_t)b) >> 16); }
/* RSP vmulf: fractional multiply, rounded. */
static inline int16_t mulf(int16_t a, int16_t b) { return sat16(((int64_t)a * b * 2 + 0x8000) >> 16); }

static inline uint16_t scr16(unsigned off) { return (uint16_t)((s.scratch[(off) ^ 3] << 8) | s.scratch[(off + 1) ^ 3]); }
static inline void scr16_set(unsigned off, uint16_t v) { s.scratch[off ^ 3] = (uint8_t)(v >> 8); s.scratch[(off + 1) ^ 3] = (uint8_t)v; }
static void scr_from_dram(struct hle_t* hle, unsigned off, uint32_t address, unsigned len) {
    for (unsigned i = 0; i < len; i++) s.scratch[(off + i) ^ 3] = *dram_u8(hle, (address & 0xfffff8) + i);
}
static void scr_to_dram(struct hle_t* hle, unsigned off, uint32_t address, unsigned len) {
    for (unsigned i = 0; i < len; i++) *dram_u8(hle, (address & 0xfffff8) + i) = s.scratch[(off + i) ^ 3];
}

static void UNKNOWN(struct hle_t* hle, uint32_t w1, uint32_t w2) { (void)hle; (void)w1; (void)w2; }

static void LOADADPCM(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    dram_load_u16(hle, (uint16_t*)hle->alist_nead.table, w2 & 0xffffff, (uint16_t)w1 >> 1);
}
static void SETLOOP(struct hle_t* hle, uint32_t w1, uint32_t w2) { (void)hle; (void)w1; s.loop = w2 & 0xffffff; }
static void SETBUFF(struct hle_t* hle, uint32_t w1, uint32_t w2) { (void)hle; s.in = w1; s.out = w2 >> 16; s.count = w2; }

static void ADPCM(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    uint8_t flags = w1 >> 16;
    alist_adpcm(hle, flags & 1, flags & 2, flags & 4, s.out, s.in, (s.count + 0x1f) & ~0x1f,
                hle->alist_nead.table, s.loop, w2 & 0xffffff);
}

static void CLEARBUFF(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    uint16_t count = w2 & 0xfff;
    if (count) alist_clear(hle, (uint16_t)w1, count);
}
static void LOADBUFF(struct hle_t* hle, uint32_t w1, uint32_t w2) { alist_load(hle, w1 & 0xfff, w2 & 0xffffff, (w1 >> 12) & 0xfff); }
static void SAVEBUFF(struct hle_t* hle, uint32_t w1, uint32_t w2) { alist_save(hle, w1 & 0xfff, w2 & 0xffffff, (w1 >> 12) & 0xfff); }

/* MIXER: dst = dst * 0x7fff + src * gain, as vmulf + vmacf (rounded), 16 samples at a time. */
static void MIXER(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    int count = (w1 >> 12) & 0xff0;
    int16_t gain = (int16_t)w1;
    uint16_t dst = w2, src = w2 >> 16;
    do {
        for (int i = 0; i < 32; i += 2) {
            int16_t* d = smp(hle, dst + i);
            int64_t acc = (int64_t)*d * 0x7fff * 2 + 0x8000 + (int64_t)*smp(hle, src + i) * gain * 2;
            *d = sat16(acc >> 16);
        }
        dst += 32; src += 32; count -= 32;
    } while (count > 0);
}

/* ADDMIXER: 32 samples at a time, saturating. */
static void ADDMIXER(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    int count = (w1 >> 12) & 0xff0;
    uint16_t dst = w2, src = w2 >> 16;
    do {
        for (int i = 0; i < 64; i += 2) { int16_t* d = smp(hle, dst + i); *d = sat16((int32_t)*d + *smp(hle, src + i)); }
        dst += 64; src += 64; count -= 64;
    } while (count > 0);
}

/* HILOGAIN: gain = integer (w1 bits 20-23) + fraction (bits 16-19) / 16, unsigned. */
static void HILOGAIN(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    int count = w1 & 0xffff;
    const int32_t ip = (w1 >> 20) & 0xf, frac = ((w1 >> 16) & 0xf) << 12;
    uint16_t dmem = w2 >> 16;
    do {
        for (int i = 0; i < 32; i += 2) {
            int16_t* d = smp(hle, dmem + i);
            int64_t acc = (int64_t)*d * frac + (((int64_t)*d * ip) << 16);
            *d = sat16(acc >> 16);
        }
        dmem += 32; count -= 32;
    } while (count > 0);
}

static void DMEMMOVE(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    uint16_t count = w2;
    if (count) alist_move(hle, w2 >> 16, (uint16_t)w1, (count + 3) & ~3);
}

/* DUPLICATE: the same 128 bytes, count times. */
static void DUPLICATE(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    int count = (w1 >> 16) & 0xff;
    uint16_t src = w1, dst = w2 >> 16;
    uint8_t block[128];
    for (int i = 0; i < 128; i++) block[i] = hle->alist_buffer[((src + i) ^ S8) & 0xfff];
    do {
        for (int i = 0; i < 128; i++) hle->alist_buffer[((dst + i) ^ S8) & 0xfff] = block[i];
        dst += 128; count--;
    } while (count > 0);
}

/* Command 16: count copies of len bytes (32 at a time), the source running on. */
static void COPY16(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    int count = (w1 >> 16) & 0xff;
    uint16_t src = w1, dst = w2 >> 16;
    do {
        count--;
        int len = w2 & 0xffff;
        do {
            uint8_t chunk[32];
            for (int i = 0; i < 32; i++) chunk[i] = hle->alist_buffer[((src + i) ^ S8) & 0xfff];
            for (int i = 0; i < 32; i++) hle->alist_buffer[((dst + i) ^ S8) & 0xfff] = chunk[i];
            src += 32; dst += 32; len -= 32;
        } while (len > 0);
    } while (count > 0);
}

static void INTERL(struct hle_t* hle, uint32_t w1, uint32_t w2) { alist_copy_every_other_sample(hle, (uint16_t)w2, w2 >> 16, (uint16_t)w1); }
static void INTERLEAVE(struct hle_t* hle, uint32_t w1, uint32_t w2) { alist_interleave(hle, (uint16_t)w1, w2 >> 16, (uint16_t)w2, (w1 >> 12) & 0xff0); }

/* RESAMPLE: 4-tap interpolation with the microcode's table (DMEM 0xE0) and rounding.
 * flags: 1 start from silence, 2 two earlier samples (every other one of the
 * saved four), 4 eight earlier samples (each saved one twice), else four. */
static void RESAMPLE(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    const uint8_t flags = w1 >> 16;
    const uint32_t pitch = (uint32_t)(uint16_t)w1 << 1, address = w2 & 0xffffff;
    int16_t st[4] = { 0, 0, 0, 0 };
    uint32_t accu = 0;
    if (!(flags & 1)) {
        for (int i = 0; i < 4; i++) st[i] = (int16_t)*dram_u16(hle, address + 2 * i);
        accu = *dram_u16(hle, address + 8);
    }
    uint16_t ipos;
    if (flags & 2) { ipos = s.in - 4; *smp(hle, ipos) = st[0]; *smp(hle, ipos + 2) = st[2]; }
    else if (flags & 4) { ipos = s.in - 16; for (int i = 0; i < 8; i++) *smp(hle, ipos + 2 * i) = st[i >> 1]; }
    else { ipos = s.in - 8; for (int i = 0; i < 4; i++) *smp(hle, ipos + 2 * i) = st[i]; }
    uint16_t opos = s.out;
    int count = s.count;
    do {
        for (int k = 0; k < 8; k++) {
            const unsigned lut = 0xe0 + ((accu >> 10) & 0x3f) * 8;
            int16_t p[4];
            for (int t = 0; t < 4; t++) p[t] = mulf(*smp(hle, ipos + 2 * t), *smp(hle, lut + 2 * t));
            *smp(hle, opos + 2 * k) = sat16((int32_t)sat16((int32_t)p[0] + p[1]) + sat16((int32_t)p[2] + p[3]));
            accu += pitch;
            ipos += (accu >> 16) * 2;
            accu &= 0xffff;
        }
        opos += 16; count -= 16;
    } while (count > 0);
    for (int i = 0; i < 4; i++) *dram_u16(hle, address + 2 * i) = (uint16_t)*smp(hle, ipos + 2 * i);
    *dram_u16(hle, address + 8) = (uint16_t)accu;
}

/* RESAMPLE_ZOH: byte position in Q16, pitch x4, four samples at a time. */
static void RESAMPLE_ZOH(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    uint32_t pos = ((uint32_t)s.in << 16) | (w2 & 0xffff);
    const uint32_t step = (w1 & 0xffff) << 2;
    uint16_t out = s.out;
    int count = (int16_t)s.count;
    do {
        for (int i = 0; i < 4; i++) { *smp(hle, out + 2 * i) = *smp(hle, (pos >> 16) & 0xfffe); pos += step; }
        out += 8; count -= 8;
    } while (count > 0);
}

static void ENVSETUP1(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    (void)hle;
    memset(s.env, 0, sizeof(s.env));
    s.step_w = w1 & 0xffff;
    s.env[4] = (w1 >> 8) & 0xff00;
    s.env[5] = s.env[4] + s.step_w;
    s.step_l = w2 >> 16;
    s.step_r = w2;
}
static void ENVSETUP2(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    (void)hle; (void)w1;
    s.env[0] = w2 >> 16; s.env[1] = s.env[0] + s.step_l;
    s.env[2] = w2;       s.env[3] = s.env[2] + s.step_r;
}

/* ENVMIXER: 16 samples at a time, the first 8 at one volume and the next 8
 * at the next; each pass the volumes move on by twice their steps. */
static void ENVMIXER(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    uint16_t in = (w1 >> 12) & 0xff0;
    int count = (w1 >> 8) & 0xff;
    const bool swap = (w1 >> 4) & 1;
    uint16_t dl = (w2 >> 20) & 0xff0, dr = (w2 >> 12) & 0xff0, wl = (w2 >> 4) & 0xff0, wr = (w2 << 4) & 0xff0;
    const uint16_t x0 = (uint16_t)-(int)((w1 & 2) >> 1), x1 = (uint16_t)-(int)(w1 & 1);
    const uint16_t x2 = (uint16_t)-(int)((w1 & 8) >> 1), x3 = (uint16_t)-(int)((w1 & 4) >> 1);
    const uint16_t sl = (uint16_t)(s.step_l * 2), sr = (uint16_t)(s.step_r * 2), sw = (uint16_t)(s.step_w * 2);
    do {
        for (int h = 0; h < 2; h++) {
            for (int i = 0; i < 8; i++) {
                const uint16_t o = (uint16_t)(h * 16 + i * 2);
                const int16_t x = *smp(hle, in + o);
                const int16_t a = (int16_t)(mudm(x, s.env[0 + h]) ^ x0), b = (int16_t)(mudm(x, s.env[2 + h]) ^ x1);
                int16_t* p;
                p = smp(hle, dl + o); *p = sat16((int32_t)*p + a);
                p = smp(hle, dr + o); *p = sat16((int32_t)*p + b);
                const int16_t wa = (int16_t)(mudm(a, s.env[4 + h]) ^ x2), wb = (int16_t)(mudm(b, s.env[4 + h]) ^ x3);
                p = smp(hle, wl + o); *p = sat16((int32_t)*p + (swap ? wb : wa));
                p = smp(hle, wr + o); *p = sat16((int32_t)*p + (swap ? wa : wb));
            }
        }
        s.env[0] += sl; s.env[1] += sl; s.env[2] += sr; s.env[3] += sr; s.env[4] += sw; s.env[5] += sw;
        in += 32; dl += 32; dr += 32; wl += 32; wr += 32;
        count -= 16;
    } while (count > 0);
}

/* FILTER. flags 2+: setup (count, and the 8 coefficients: DMA of 0x18 bytes
 * to DMEM 0xFE0). flags 0 (state from RDRAM) / 1 (from silence): the run.
 * Output lane j of each 8 samples = sum over the 15 samples x[-7..7] of
 * C[j - i] x[i], C read from DMEM 0xFE0 + 2n (zeros below it). */
static void FILTER(struct hle_t* hle, uint32_t w1, uint32_t w2) {
    const uint8_t flags = w1 >> 16;
    const uint32_t address = w2 & 0xffffff;
    memset(&s.scratch[0x00], 0, 0x10);
    if (flags > 1) {
        s.filter_count = w1;
        memset(&s.scratch[0x10], 0, 0x10);
        memset(&s.scratch[0x30], 0, 0x10);
        scr_from_dram(hle, 0x20, address, 0x10);
        return;
    }
    if (flags == 0) scr_from_dram(hle, 0x00, address, 0x10);
    int16_t prev[8], cur[8];
    for (int i = 0; i < 8; i++) prev[i] = (int16_t)scr16(2 * i);
    int16_t C[30];   /* C[n + 15] = DMEM 0xFE0 + 2n, n = -15..14 */
    for (int n = -15; n <= 14; n++) C[n + 15] = (int16_t)scr16(0x20 + 2 * n);
    uint16_t dmem = w1;
    int count = s.filter_count;
    do {
        for (int i = 0; i < 8; i++) cur[i] = *smp(hle, dmem + 2 * i);
        for (int j = 0; j < 8; j++) {
            int64_t acc = 0x8000;
            for (int i = -7; i <= 7; i++) {
                const int16_t x = i < 0 ? prev[8 + i] : cur[i];
                acc += (int64_t)C[j - i + 15] * x * 2;
            }
            *smp(hle, dmem + 2 * j) = sat16(acc >> 16);
        }
        memcpy(prev, cur, sizeof(prev));
        dmem += 16; count -= 16;
    } while (count > 0);
    for (int i = 0; i < 8; i++) scr16_set(2 * i, (uint16_t)cur[i]);
    scr_to_dram(hle, 0x00, address, 0x10);
}

void nead1080_begin_task(const uint8_t* task_copy_dmem_fc0) {
    memcpy(s.scratch, task_copy_dmem_fc0, 0x40);
}

void alist_process_nead_1080_port(struct hle_t* hle) {
    static const acmd_callback_t ABI[0x18] = {
        UNKNOWN,        ADPCM,          CLEARBUFF,      UNKNOWN,
        ADDMIXER,       RESAMPLE,       RESAMPLE_ZOH,   FILTER,
        SETBUFF,        DUPLICATE,      DMEMMOVE,       LOADADPCM,
        MIXER,          INTERLEAVE,     HILOGAIN,       SETLOOP,
        COPY16,         INTERL,         ENVSETUP1,      ENVMIXER,
        LOADBUFF,       SAVEBUFF,       ENVSETUP2,      UNKNOWN
    };
    alist_process(hle, ABI, 0x18);
}
