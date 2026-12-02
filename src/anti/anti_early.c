// ============================================================
// anti_early.c - điều phối lớp anti
//
// Ghi chú quan trọng: các module phải *im lặng*. Không in tên module,
// không in chuỗi "anti", "frida", "jailbreak" ra log ở build release
// (log.c tự tắt khi DEBUG=0, nhưng vẫn giữ nguyên tắc).
// ============================================================
#include "anti.h"
#include "hook.h"
#include "../common/log.h"
#include "../common/obfstr.h"
#include "../util/config.h"

#include <string.h>

static anti_stats_t g_stats;
static bool         g_early_done = false;

const anti_stats_t *anti_stats(void) { return &g_stats; }

int anti_level(void) { return g_stats.level; }

void anti_early(void) {
    if (g_early_done) return;
    g_early_done = true;

    memset(&g_stats, 0, sizeof(g_stats));

    /* Mức mặc định: lấy từ config, chưa có thì STRONG */
    int lvl = g_cfg.stealth;
    if (lvl <= 0) lvl = 2;      /* STEALTH_STRONG */
    g_stats.level = lvl;

    /* log: tắt ở build release */
#if DEBUG == 0
    ffvn_log_set_level(0);
#else
    ffvn_log_set_level(3);
#endif

    LOGI("anti: early done, level=%d", lvl);
}

void anti_set_level(int level) {
    if (level < 0) level = 0;
    if (level > 3) level = 3;
    g_stats.level = level;
    g_cfg.stealth = level;
    LOGI("anti: doi muc -> %d", level);
}

static void mark(uint32_t bit, bool ok) {
    if (ok) g_stats.installed_mask |= bit;
    else    g_stats.failures++;
}

void anti_install(void) {
    if (!g_early_done) anti_early();

    int lvl = g_stats.level;
    if (lvl <= 0) { LOGI("anti: tat theo config"); return; }

    /* ---- mức 1: BASIC ---- */
    mark(ANTI_SYSCTL, anti_sysctl_install());
    mark(ANTI_FS,     anti_fs_install());
    mark(ANTI_THREAD, anti_thread_install());
    mark(ANTI_PTRACE, anti_ptrace_install());

    /* ---- mức 2: STRONG ---- */
    if (lvl >= 2) {
        mark(ANTI_FRIDA,     anti_frida_install());
        mark(ANTI_JB,        anti_jb_install());
        mark(ANTI_CSOPS,     anti_csops_install());
        mark(ANTI_INTEGRITY, anti_integrity_install());
        mark(ANTI_MEMORY,    anti_memory_install());
    }

    g_stats.hooks = hook_count();
    g_stats.last_score = 40 - (int)(g_stats.installed_mask & 0x1FF) * 3;
    if (g_stats.last_score < 0) g_stats.last_score = 0;

    LOGI("anti: install xong mask=%#x hooks=%d fails=%d",
         g_stats.installed_mask, g_stats.hooks, g_stats.failures);
}

void anti_tick(void) {
    g_stats.ticks++;

    if (g_stats.level >= 2) {
        anti_integrity_tick();
        anti_memory_tick();
    }

    /* tự gắn lại hook nếu anti-cheat gỡ (mỗi 4 tick) */
    if ((g_stats.ticks & 3) == 0 && g_stats.hooks > hook_count()) {
        LOGI("anti: thay hook bi go -> gan lai");
        anti_install();
    }
}

void anti_shutdown(void) {
    hook_uninstall_all();
    g_stats.hooks = 0;
    LOGI("anti: shutdown");
}

void anti_on_menu_open(void) {
    anti_memory_protect_menu(false);
}

void anti_on_menu_close(void) {
    if (g_cfg.wipe_on_close) {
        obf_wipe();
        anti_memory_protect_menu(true);
    }
}
