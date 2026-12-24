/* Glue between mupen64plus-rsp-hle's audio list code (GPL-2) and the
   recomp runtime: runs 1080 Snowboarding's audio task (nead ABI) on the CPU. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "hle_internal.h"
#include "ucodes.h"
void alist_process_nead_1080_port(struct hle_t* hle);
void nead1080_begin_task(const unsigned char* fc0);

static struct hle_t g_hle;
static unsigned char g_dmem[0x1000] __attribute__((aligned(16)));
static unsigned int g_status;
static int g_warns;

void HleVerboseMessage(void* u, const char* m, ...) { (void)u; (void)m; }
void HleInfoMessage(void* u, const char* m, ...) { (void)u; (void)m; }
void HleErrorMessage(void* u, const char* m, ...) { va_list a; (void)u; if (g_warns++ < 8) { va_start(a, m); fprintf(stderr, "[nead] "); vfprintf(stderr, m, a); fputc('\n', stderr); va_end(a); } }
void HleWarnMessage(void* u, const char* m, ...) { va_list a; (void)u; if (g_warns++ < 8) { va_start(a, m); fprintf(stderr, "[nead] "); vfprintf(stderr, m, a); fputc('\n', stderr); va_end(a); } }
int HleForwardTask(void* u) { (void)u; return -1; }
void rsp_break(struct hle_t* hle, unsigned int setbits) { (void)hle; g_status |= setbits; }

/* task: the OSTask as librecomp copies it to DMEM 0xFC0 (host-order words). */
void nead1080_run(unsigned char* rdram, const void* task) {
    g_hle.dram = rdram;
    g_hle.dmem = g_dmem;
    g_hle.sp_status = &g_status;
    /* As librecomp's run_task: DMEM 0..0xF80 from the task's ucode data, then the task at 0xFC0. */
    {
        unsigned int ud;
        memcpy(&ud, (const unsigned char*)task + 0x18, 4);
        ud &= 0xFFFFF8;
        memcpy(g_dmem, rdram + ud, 0xF80);
        memcpy(g_hle.alist_buffer, rdram + ud, 0xF80);
    }
    memcpy(&g_dmem[0xFC0], task, 0x40);
    nead1080_begin_task(&g_dmem[0xFC0]);
    if (getenv("MUPEN")) alist_process_nead_1080(&g_hle); else alist_process_nead_1080_port(&g_hle);
}
unsigned char* nead1080_dmem(void) { return g_dmem; }
void nead1080_reset(void) { memset(&g_hle.alist_nead, 0, sizeof(g_hle.alist_nead)); memset(g_dmem, 0, sizeof(g_dmem)); memset(g_hle.alist_buffer, 0, sizeof(g_hle.alist_buffer)); }
