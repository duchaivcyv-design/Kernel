// ============================================================
// kern.c - bộ chọn backend + wrapper đọc/ghi an toàn
// ============================================================
#include "kern.h"
#include "koff.h"
#include "../common/log.h"

#include <string.h>

#define KERN_MAX_BACKENDS 4
#define KERN_FAIL_LIMIT_DEFAULT 8

static const kern_ops_t *g_ops[KERN_MAX_BACKENDS];
static int               g_nops   = 0;
static const kern_ops_t *g_cur    = NULL;
static bool              g_inited = false;
static int               g_fail_limit = KERN_FAIL_LIMIT_DEFAULT;
static int               g_fail_run   = 0;
static uint64_t          g_base = 0;
static kern_stats_t      g_stats;

void kern_register(const kern_ops_t *ops) {
    if (!ops || g_nops >= KERN_MAX_BACKENDS) return;
    /* trùng tên -> bỏ */
    for (int i = 0; i < g_nops; i++)
        if (g_ops[i]->id == ops->id) return;
    g_ops[g_nops++] = ops;
    LOGD("kern: dang ky backend %s (prio %d)", ops->name, ops->prio);
}

int kern_backend_count(void) { return g_nops; }

static const kern_ops_t *pick(void) {
    const kern_ops_t *best = NULL;
    for (int i = 0; i < g_nops; i++) {
        const kern_ops_t *o = g_ops[i];
        if (!o->probe) continue;
        bool ok = false;
        /* probe phải rẻ và không crash: backend tự kiểm tra dlsym + 1 lần đọc nhỏ */
        ok = o->probe();
        LOGI("kern: probe %s -> %s", o->name, ok ? "OK" : "no");
        if (ok && (!best || o->prio > best->prio)) best = o;
    }
    return best;
}

bool kern_init(void) {
    if (g_inited) return g_cur != NULL;
    g_inited = true;
    memset(&g_stats, 0, sizeof(g_stats));

    const kern_ops_t *o = pick();
    if (!o) {
        /* fallback userland: vẫn "ready" ở mức user để menu biết là không có kernel */
        for (int i = 0; i < g_nops; i++)
            if (g_ops[i]->id == KB_USER) { o = g_ops[i]; break; }
    }
    g_cur = o;
    if (o) {
        g_stats.backend = o->id;
        LOGI("kern: dung backend %s", o->name);
    } else {
        g_stats.backend = KB_NONE;
        LOGE("kern: khong co backend nao");
        return false;
    }
    kern_probe_base();
    return g_cur->id != KB_NONE;
}

void kern_fini(void) {
    if (g_cur && g_cur->fini) g_cur->fini();
    g_cur = NULL;
    g_inited = false;
}

bool kern_ready(void) { return g_cur && g_cur->id >= KB_LIBKRW; }

kern_backend_t kern_backend(void) { return g_cur ? g_cur->id : KB_NONE; }

const char *kern_backend_name(void) { return g_cur ? g_cur->name : "none"; }

bool kern_read(uint64_t kaddr, void *buf, size_t len) {
    if (!g_cur || !buf || !len) return false;
    if (!kern_ptr_ok(kaddr)) { g_stats.fails++; return false; }
    bool ok = g_cur->read ? g_cur->read(kaddr, buf, len) : false;
    if (ok) {
        g_stats.reads++;
        g_fail_run = 0;
    } else {
        g_stats.fails++;
        if (++g_fail_run > g_fail_limit) {
            LOGE("kern: qua nhieu loi lien tiep -> ha backend");
            g_cur = NULL;           /* hạ mềm, không panic */
        }
    }
    return ok;
}

bool kern_write(uint64_t kaddr, const void *buf, size_t len) {
    if (!g_cur || !buf || !len) return false;
    if (!kern_ptr_ok(kaddr)) { g_stats.fails++; return false; }
    bool ok = g_cur->write ? g_cur->write(kaddr, buf, len) : false;
    if (ok) { g_stats.writes++; g_fail_run = 0; }
    else {
        g_stats.fails++;
        if (++g_fail_run > g_fail_limit) {
            LOGE("kern: qua nhieu loi lien tiep -> ha backend");
            g_cur = NULL;
        }
    }
    return ok;
}

uint64_t kern_read64(uint64_t a) { uint64_t v = 0; kern_read(a, &v, sizeof(v)); return v; }
uint32_t kern_read32(uint64_t a) { uint32_t v = 0; kern_read(a, &v, sizeof(v)); return v; }
uint16_t kern_read16(uint64_t a) { uint16_t v = 0; kern_read(a, &v, sizeof(v)); return v; }
uint8_t  kern_read8(uint64_t a)  { uint8_t  v = 0; kern_read(a, &v, sizeof(v)); return v; }

bool kern_write64(uint64_t a, uint64_t v) { return kern_write(a, &v, sizeof(v)); }
bool kern_write32(uint64_t a, uint32_t v) { return kern_write(a, &v, sizeof(v)); }

bool kern_read_cstr(uint64_t a, char *out, size_t max) {
    if (!out || max < 2) return false;
    out[0] = 0;
    size_t n = max - 1;
    if (n > 128) n = 128;
    if (!kern_read(a, out, n)) return false;
    out[n] = 0;
    /* cắt tại NUL đầu tiên */
    for (size_t i = 0; i < n; i++) if (out[i] == 0) return true;
    out[n] = 0;
    return true;
}

uint64_t kern_base(void) { return g_base; }

uint64_t kern_slide(void) {
    /* slide = base thực - base tĩnh của kernelcache (0xfffffff007004000 trên arm64e) */
    if (!g_base) return 0;
    return g_base - 0xfffffff007004000ull;
}

bool kern_set_base(uint64_t base) {
    if (!kern_ptr_ok(base)) return false;
    g_base = base;
    g_stats.base = base;
    return true;
}

bool kern_probe_base(void) {
    if (!g_cur) return false;
    /* libkrw / kfd tự báo base; nếu backend không có thì để 0 */
    if (g_cur->id == KB_LIBKRW || g_cur->id == KB_KFD) {
        /* backend đã set qua kern_set_base() trong probe của nó */
        return g_base != 0;
    }
    return false;
}

bool kern_ptr_ok(uint64_t p) {
    if (p < 0xffff000000000000ull) return false;   /* không phải vùng kernel */
    if (p == 0xffffffffffffffffull) return false;
    return true;
}

uint64_t kern_add(uint64_t base, uint32_t off) {
    if (!base) return 0;
    uint64_t r = base + off;
    if (r < base) return 0;
    return r;
}

const kern_stats_t *kern_stats(void) { return &g_stats; }
void kern_reset_stats(void) { memset(&g_stats, 0, sizeof(g_stats)); }
void kern_set_fail_limit(int n) { g_fail_limit = n > 0 ? n : 1; }
