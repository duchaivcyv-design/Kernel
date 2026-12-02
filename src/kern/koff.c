// ============================================================
// koff.c - quản lý bảng offset + sanity check
//
// Mục tiêu: nếu bảng offset sai, phải fail *mềm* (trả false, hạ userland)
// chứ không được panic máy người dùng.
// ============================================================
#include "koff.h"
#include "../common/log.h"

#include <string.h>
#include <stdio.h>

static koff_t  g_tbl;
static bool    g_loaded   = false;
static bool    g_verified = false;
static char    g_why[96]  = "chua nap";

/* Giá trị tối thiểu/tối đa hợp lý cho từng offset (chặn rác) */
#define OFF_MIN 0x08u
#define OFF_MAX 0x2000u

static bool off_ok(uint32_t v) {
    return v >= OFF_MIN && v <= OFF_MAX && (v & 1u) == 0; /* offset luôn chẵn trên 64-bit */
}

static bool table_shape_ok(const koff_t *t) {
    if (!t) return false;
    if (t->magic != KOFF_MAGIC)       return false;
    if (t->size != sizeof(koff_t))    return false;
    if (t->ios_major < 15 || t->ios_major > 19) return false;

    /* Nhóm field bắt buộc: thiếu 1 cái là walk sai ngay.
       (proc_list / map_hdr_links / vme_links có thể = 0 vì links nằm đầu struct) */
    const uint32_t must[] = {
        t->proc_pid, t->proc_task,
        t->task_vm_map, t->task_proc,
        t->map_hdr, t->vme_start, t->vme_end, t->vme_size,
    };
    for (unsigned i = 0; i < sizeof(must) / sizeof(must[0]); i++)
        if (!off_ok(must[i])) return false;

    /* các field links: cho phép 0 nhưng nếu khác 0 thì phải chẵn và trong range */
    const uint32_t maybe_zero[] = { t->proc_list, t->map_hdr_links, t->vme_links };
    for (unsigned i = 0; i < sizeof(maybe_zero) / sizeof(maybe_zero[0]); i++)
        if (maybe_zero[i] != 0 && !off_ok(maybe_zero[i])) return false;

    /* vme_size phải là bội 8 và trong khoảng thực tế của iOS */
    if ((t->vme_size & 7u) != 0) return false;
    if (t->vme_size < 0x40 || t->vme_size > 0x200) return false;

    return true;
}

const koff_t *koff_default(void) {
    static koff_t zero;
    memset(&zero, 0, sizeof(zero));
    zero.magic = KOFF_MAGIC;
    zero.size  = sizeof(koff_t);
    return &zero;
}

bool koff_load(const koff_t *t) {
    g_verified = false;
    g_loaded   = false;
    snprintf(g_why, sizeof(g_why), "bang khong hop le");

    if (!t) return false;
    if (!table_shape_ok(t)) {
        LOGE("koff: bang sai hinh dang (magic=%08x size=%u)", t->magic, t->size);
        return false;
    }

    memcpy(&g_tbl, t, sizeof(g_tbl));
    g_loaded = true;
    snprintf(g_why, sizeof(g_why), "da nap, chua verify");
    LOGI("koff: nap bang iOS %u.%u", t->ios_major, t->ios_minor);
    return true;
}

const koff_t *koff_active(void) {
    return g_loaded ? &g_tbl : NULL;
}

bool koff_verified(void) { return g_verified; }

void koff_mark_verified(bool ok, const char *why) {
    g_verified = ok;
    if (why) snprintf(g_why, sizeof(g_why), "%s", why);
    if (ok) LOGI("koff: verify OK");
    else    LOGE("koff: verify FAIL (%s) -> ha xuong userland", g_why);
}

void koff_dump(void) {
    if (!g_loaded) { LOGI("koff: chua nap bang"); return; }
    LOGI("koff: ios=%u.%u proc{pid=%#x task=%#x list=%#x} task{map=%#x proc=%#x} "
         "vme{size=%#x start=%#x end=%#x} pte_shift=%u",
         g_tbl.ios_major, g_tbl.ios_minor,
         g_tbl.proc_pid, g_tbl.proc_task, g_tbl.proc_list,
         g_tbl.task_vm_map, g_tbl.task_proc,
         g_tbl.vme_size, g_tbl.vme_start, g_tbl.vme_end, g_tbl.pte_shift);
}
