// Host test: 1080 Snowboarding's audio microcode (recompiled aspMain, the
// reference) against the nead HLE (mupen64plus-rsp-hle's alist_nead), on
// random command lists. RDRAM must come out byte for byte the same.
//   nead_test <rom.z64> [cases] [seed]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>
#include <chrono>

#include "librecomp/rsp.hpp"

RspExitReason aspMain(uint8_t* rdram, uint32_t ucode_addr);
extern "C" void nead1080_run(unsigned char* rdram, const void* task);
extern "C" void nead1080_reset(void);
extern "C" int nead1080_librecomp_dma;

namespace {
int g_maxd = 0, g_tol = 0;
constexpr size_t kMem = 16u * 1024 * 1024;
constexpr uint32_t kUcodeData = 0x84B20, kList = 0x200000, kWin = 0x300000, kWinSize = 0x40000, kDump = 0x380000;
constexpr uint32_t kLo = 0x580, kHi = 0xF70;   // DMEM the lists may use (below: tables, 0x340 codebook)
std::mt19937 rng;
uint32_t R(uint32_t n) { return n ? rng() % n : 0; }
bool C(int pct) { return (int)R(100) < pct; }
void w32(std::vector<uint8_t>& m, uint32_t a, uint32_t v) { memcpy(&m[a & 0xFFFFFC], &v, 4); }
void wb(std::vector<uint8_t>& m, uint32_t a, uint8_t v) { m[(a & 0xFFFFFF) ^ 3] = v; }
uint32_t wa(uint32_t align) { return (kWin + R(kWinSize - 0x2000)) & ~(align - 1); }
// A DMEM range of len bytes inside [kLo, kHi), aligned.
uint32_t dm(uint32_t len, uint32_t align = 16) {
    if (len >= kHi - kLo) len = kHi - kLo - 16;
    uint32_t a = kLo + R(kHi - kLo - len);
    a = (a + align - 1) & ~(align - 1);
    if (a + len > kHi) a -= align;
    return a;
}

void prepare_dmem(uint8_t* rdram, const OSTask& task) {
    memset(dmem, 0, 0x1000);
    memcpy(&dmem[0xFC0], &task, sizeof(OSTask));
    dma_rdram_to_dmem(rdram, 0, task.t.ucode_data, 0xF80 - 1);
}

// k disjoint DMEM ranges (each len bytes, with 16 bytes of slack around).
std::vector<uint32_t> dms(std::initializer_list<uint32_t> lens, uint32_t align = 16) {
    for (int t = 0; t < 1000; t++) {
        std::vector<uint32_t> out;
        bool ok = true;
        std::vector<uint32_t> L(lens);
        for (size_t i = 0; i < L.size() && ok; i++) {
            uint32_t a = dm(L[i] + 32, align) + 16;
            for (size_t j = 0; j < out.size(); j++) if (a < out[j] + L[j] + 16 && out[j] < a + L[i] + 16) ok = false;
            out.push_back(a);
        }
        if (ok) { for (auto& a : out) a &= ~(align - 1); return out; }
    }
    return std::vector<uint32_t>(lens.size(), kLo);
}

struct Gen {
    std::vector<uint8_t>* mem = nullptr;
    std::vector<uint32_t> cmds;
    uint32_t npred = 1;
    std::vector<uint32_t> ignore;   // pairs: RDRAM address, length (the microcode's scratch written past a state)
    bool have_buf = false, have_cb = false, have_loop = false, have_env = false, have_filt = false;
    void put(uint32_t op, uint32_t w1, uint32_t w2) { cmds.push_back((op << 24) | (w1 & 0xFFFFFF)); cmds.push_back(w2); }
    void setbuff(uint32_t in, uint32_t out, uint32_t count) { put(8, in, (out << 16) | count); have_buf = true; }
    void one(int only) {
        int op = only >= 0 ? only : (int)R(24);
        switch (op) {
            case 2: { uint32_t n = (1 + R(0x10)) * 64; put(2, dm(n), n); break; }
            case 20: case 21: { uint32_t n = (1 + R(0x10)) * 64; put(op, (n << 12) | dm(n), wa(16)); break; }
            case 11: {   // codebook: predictor coefficients of a modest size (Q11)
                uint32_t n = 0x20 * (1 + R(8)), a = wa(16);
                for (uint32_t i = 0; i < n; i += 2) { uint16_t v = (uint16_t)((int)R(0x1400) - 0xA00); wb(*mem, a + i, v >> 8); wb(*mem, a + i + 1, v & 0xFF); }
                put(11, n, a); have_cb = true; npred = n / 0x20; break;
            }
            case 15: put(15, 0, wa(16)); have_loop = true; break;
            case 1: {   // ADPCM
                if (!have_cb) one(11);
                const uint32_t flags = getenv("FLAGS") ? (uint32_t)atoi(getenv("FLAGS")) : (R(8) & (have_loop ? 7 : 5));
                if ((flags & 2) && !have_loop) one(15);
                uint32_t count = (1 + R(10)) * 32, inlen = count / 32 * ((flags & 4) ? 5 : 9) + 16;
                auto d = dms({count + 48, inlen + 32}, 16);
                uint32_t out = d[0], in = d[1];
                {   // valid frames: scale 0..12, a predictor the codebook has
                    const uint32_t fl = (flags & 4) ? 5 : 9, src = wa(16), len = (inlen + 15) & ~15u;
                    for (uint32_t i = 0; i < len; i++) wb(*mem, src + i, (uint8_t)rng());
                    for (uint32_t i = 0; i + fl <= len; i += fl) wb(*mem, src + i, (uint8_t)((R(13) << 4) | R(npred)));
                    put(20, (len << 12) | (in & ~15u), src);
                    in = in & ~15u;
                }
                setbuff(in, out, count);
                put(1, flags << 16, wa(16));
                break;
            }
            case 5: case 6: {   // RESAMPLE / RESAMPLE_ZOH
                uint32_t pitch = R(4) == 0 ? R(0x10000) : 0x2000 + R(0x8000);
                uint32_t count = (1 + R(10)) * 16;
                uint32_t inlen = (uint32_t)((uint64_t)count * (pitch * 2 + 0x10000) / 0x10000) + 64;
                uint32_t out = dm(count), in;
                int tries = 0;
                do in = dm(inlen + 32, 16) + 16; while (tries++ < 100 && in < out + count + 16 && in + inlen + 16 > out);
                if (tries > 100) break;
                setbuff(in, out, count);
                if (op == 5) { uint32_t st = wa(16); put(5, ((uint32_t)(R(2) | (R(3) == 0 ? 2 : R(3) == 0 ? 4 : 0)) << 16) | (pitch & 0xFFFF), st); ignore.push_back(st + 10); ignore.push_back(30); }
                else put(6, pitch & 0xFFFF, R(0x10000));
                break;
            }
            case 18: put(18, R(0x1000000), rng()); have_env = true; break;
            case 22: put(22, 0, rng()); break;
            case 19: {   // ENVMIXER
                one(18); one(22);
                uint32_t cnt = 1 + R(12);
                uint32_t len = cnt * 16;
                auto r = dms({len, len, len, len, len});
                uint32_t i = r[0] >> 4, a = r[1] >> 4, b = r[2] >> 4, c = r[3] >> 4, d = r[4] >> 4;
                put(19, (i << 16) | (cnt << 8) | R(32), (a << 24) | (b << 16) | (c << 8) | d);
                break;
            }
            case 12: { uint32_t n = (1 + R(0x8)) * 64; auto d = dms({n, n}); put(12, ((n & 0xff0) << 12) | R(0x10000), (d[0] << 16) | d[1]); break; }
            case 4: { uint32_t n = (1 + R(0x8)) * 64; auto d = dms({n, n}); put(4, (n & 0xff0) << 12, (d[0] << 16) | d[1]); break; }
            case 13: { uint32_t n = (1 + R(0x8)) * 64; auto d = dms({n * 2, n, n}); put(13, ((n & 0xff0) << 12) | d[0], (d[1] << 16) | d[2]); break; }
            case 14: { uint32_t n = (1 + R(0x10)) * 64; put(14, (R(256) << 16) | n, dm(n) << 16); break; }
            case 10: { uint32_t n = (1 + R(0x8)) * 64; auto d = dms({n + 4, n + 4}, 4); put(10, d[0], (d[1] << 16) | n); break; }
            case 9: { uint32_t c = 1 + R(8); auto d = dms({128, 128 * c}); put(9, (c << 16) | d[0], d[1] << 16); break; }
            case 17: { uint32_t n = (1 + R(0x20)) * 16; auto d = dms({n * 4, n * 2}); put(17, n, (d[0] << 16) | d[1]); break; }
            case 7: {   // FILTER: setup (flags 2), then a run
                uint32_t lut = wa(16);
                put(7, (2 << 16) | ((1 + R(8)) * 16), lut);
                put(7, (R(2) << 16) | dm(0x100), wa(16));
                break;
            }
            case 16: { uint32_t c = 1 + R(3), n = (1 + R(4)) * 32; auto d = dms({c * n, c * n}); put(16, (c << 16) | d[0], (d[1] << 16) | n); break; }
            default: break;
        }
    }
};

}   // namespace

int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "usage: nead_test rom.z64 [cases] [seed] [only-op]\n"); return 2; }
    FILE* f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    std::vector<uint8_t> rom(16 << 20);
    fread(rom.data(), 1, rom.size(), f); fclose(f);
    int cases = argc > 2 ? atoi(argv[2]) : 200;
    rng.seed(argc > 3 ? atoi(argv[3]) : 1);
    int only = argc > 4 ? atoi(argv[4]) : -1;
    recomp::rsp::constants_init();
    nead1080_librecomp_dma = 1;

    std::vector<uint8_t> base(kMem);
    // The microcode's data image (ROM 0xDBF730), as the game has it at 0x80084B20.
    for (uint32_t i = 0; i < 0xF80; i++) wb(base, kUcodeData + i, rom[0xDBF730 + i]);
    int bad = 0;
    if (getenv("TOL")) g_tol = atoi(getenv("TOL"));
    double t_ref = 0, t_hle = 0;
    for (int c = 0; c < cases; c++) {
        std::vector<uint8_t> m = base;
        // Window: 16-bit samples of modest size (FULL=1: any 32-bit values).
        const int amp = getenv("FULL") ? 0 : 6000 + (int)R(10000);
        for (uint32_t a = kWin; a < kWin + kWinSize; a += 4) {
            if (!amp) { w32(m, a, rng()); continue; }
            uint32_t hi = (uint16_t)((int)R(2 * amp) - amp), lo = (uint16_t)((int)R(2 * amp) - amp);
            w32(m, a, (hi << 16) | lo);
        }
        // Samples (signed 16-bit, modest) through part of the window.
        Gen g;
        g.mem = &m;
        g.one(20);   // something loaded into DMEM first
        int n = getenv("NCMD") ? atoi(getenv("NCMD")) : 1 + (int)R(30);
        for (int i = 0; i < n; i++) g.one(only);
        if (getenv("TRUNC")) { size_t k = (size_t)atoi(getenv("TRUNC")) * 2; if (k < g.cmds.size()) g.cmds.resize(k); }
        // Everything the list may use, saved for the comparison.
        g.put(21, (((kHi - kLo) & 0xFFF) << 12) | kLo, kDump);
        for (size_t i = 0; i < g.cmds.size(); i++) w32(m, kList + 4 * i, g.cmds[i]);
        OSTask task{};
        task.t.type = M_AUDTASK;
        task.t.ucode_data = 0x80000000 | kUcodeData;
        task.t.ucode_data_size = 0x800;
        task.t.data_ptr = 0x80000000 | kList;
        task.t.data_size = (uint32_t)g.cmds.size() * 4;
        std::vector<uint8_t> a = m, b = m;
        auto t0 = std::chrono::steady_clock::now();
        prepare_dmem(a.data(), task);
        RspExitReason r = aspMain(a.data(), 0);
        auto t1 = std::chrono::steady_clock::now();
        nead1080_reset();
        nead1080_run(b.data(), &task);
        auto t2 = std::chrono::steady_clock::now();
        t_ref += std::chrono::duration<double, std::milli>(t1 - t0).count();
        t_hle += std::chrono::duration<double, std::milli>(t2 - t1).count();
        if (r != RspExitReason::Broke) printf("case %d: reference exit %d\n", c, (int)r);
        for (size_t k = 0; k + 1 < g.ignore.size(); k += 2) for (uint32_t j = 0; j < g.ignore[k + 1]; j++) { uint32_t p = (g.ignore[k] + j) ^ 3; a[p] = b[p] = 0; }
        int maxd = 0;
        for (size_t i = 0; i + 1 < kMem; i += 2) {
            // 16-bit samples in N64 order: host bytes i^3 hi... use the word-swapped pairs
            int16_t sa = (int16_t)((a[(i ^ 2) + 1] << 8) | a[i ^ 2]), sb = (int16_t)((b[(i ^ 2) + 1] << 8) | b[i ^ 2]);
            int d = abs((int)sa - (int)sb); if (d > maxd) maxd = d;
            if (d > 4 && getenv("BIG")) printf("   big %06zx ref %d hle %d\n", i, sa, sb);
        }
        if (maxd > g_maxd) g_maxd = maxd;
        if (maxd <= g_tol) continue;
        size_t diffs = 0, first = 0;
        for (size_t i = 0; i < kMem; i++) if (a[i] != b[i]) { if (!diffs) first = i; diffs++; }
        if (diffs) {
            bad++;
            if (bad <= 10) {
                printf("case %d: %zu bytes differ, first at %06zx (%s)\n", c, diffs, first ^ 3,
                       (first >= kDump && first < kDump + 0x1000) ? "dmem dump" : "rdram");
                if (getenv("SHOW")) { int k = 0; for (size_t i = 0; i < kMem && k < 40; i++) if (a[i] != b[i]) { printf("   %06zx ref %02x hle %02x\n", i ^ 3, a[i], b[i]); k++; } }
                for (size_t i = 0; i < g.cmds.size(); i += 2) printf("   %08x %08x\n", g.cmds[i], g.cmds[i + 1]);
            }
        }
    }
    printf("max sample diff %d; %d of %d cases over tolerance; reference %.3f ms, hle %.3f ms per case\n", g_maxd, bad, cases, t_ref / cases, t_hle / cases);
    return bad ? 1 : 0;
}
