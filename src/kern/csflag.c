// ============================================================
// csflag.c - set p_csflags cho process
// ============================================================
#include "csflag.h"
#include "kproc.h"
#include "kern.h"
#include "koff.h"
#include "../common/log.h"

static uint32_t g_orig = 0;
static bool     g_saved = false;

uint32_t csflag_wanted(void) {
    /* Trông như binary do Apple ký + có platform binary:
       anti-cheat đọc thấy "sạch" thay vì thấy injected dylib. */
    return CS_VALID | CS_PLATFORM_BINARY | CS_DYLD_PLATFORM;
}

bool csflag_apply(uint64_t proc, uint32_t flags) {
    if (!proc) return false;
    if (!kern_ready()) {
        LOGE("csflag: khong co kernel backend");
        return false;
    }

    uint32_t cur = kproc_csflags(proc);
    if (!g_saved) { g_orig = cur; g_saved = true; }

    uint32_t want = cur | flags;

    /* bỏ các bit làm lộ inject */
    want &= ~CS_DEBUGGED;
    want &= ~CS_ENFORCEMENT;      /* tránh enforcement kill process */
    want &= ~CS_REQUIRE_LV;

    if (!kproc_set_csflags(proc, want)) {
        LOGE("csflag: set fail (cur=%#x want=%#x)", cur, want);
        return false;
    }

    uint32_t chk = kproc_csflags(proc);
    if ((chk & flags) != flags) {
        LOGE("csflag: verify fail (%#x)", chk);
        return false;
    }
    LOGI("csflag: %#x -> %#x", cur, chk);
    return true;
}

bool csflag_grant_self(void) {
    kproc_ref_t me;
    if (!kproc_self(&me)) {
        LOGE("csflag: chua tim thay proc cua minh");
        return false;
    }
    return csflag_apply(me.proc, csflag_wanted());
}

bool csflag_verify_self(uint32_t *out) {
    kproc_ref_t me;
    if (!kproc_self(&me)) return false;
    uint32_t v = kproc_csflags(me.proc);
    if (out) *out = v;
    return (v & CS_VALID) != 0;
}

bool csflag_restore(void) {
    if (!g_saved) return false;
    kproc_ref_t me;
    if (!kproc_self(&me)) return false;
    bool ok = kproc_set_csflags(me.proc, g_orig);
    if (ok) LOGI("csflag: khoi phuc %#x", g_orig);
    return ok;
}
