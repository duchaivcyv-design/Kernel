// ============================================================
// boot.c - chạy chuỗi "deep hide"
// ============================================================
#include "boot.h"
#include "kern.h"
#include "koff.h"
#include "kproc.h"
#include "hide.h"
#include "vmfake.h"
#include "csflag.h"
#include "../common/log.h"

#include <string.h>
#include <stdint.h>

#if defined(__APPLE__)
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#endif

static bool     g_active = false;
static uint64_t g_mod_base = 0;
static uint64_t g_mod_size = 0;

uint64_t kern_module_base(void) { return g_mod_base; }
uint64_t kern_module_size(void) { return g_mod_size; }
bool kern_stealth_active(void)  { return g_active; }

static void resolve_module_range(void) {
#if defined(__APPLE__)
    Dl_info di;
    if (!dladdr((void *)&kern_boot_stealth, &di) || !di.dli_fbase) return;

    g_mod_base = (uint64_t)di.dli_fbase;

    /* đọc __TEXT segment size từ mach header để biết range thật */
    const struct mach_header_64 *mh = (const struct mach_header_64 *)di.dli_fbase;
    const uint8_t *p = (const uint8_t *)mh + sizeof(struct mach_header_64);
    const struct load_command *lc = (const struct load_command *)p;

    for (uint32_t i = 0; i < mh->ncmds; i++) {
        if (lc->cmd == LC_SEGMENT_64) {
            const struct segment_command_64 *seg = (const struct segment_command_64 *)lc;
            if (strcmp(seg->segname, "__TEXT") == 0) {
                g_mod_size = seg->vmsize;
                break;
            }
        }
        lc = (const struct load_command *)((const uint8_t *)lc + lc->cmdsize);
    }
    if (g_mod_size == 0) g_mod_size = 0x4000;
    LOGI("boot: module %#llx + %#llx", g_mod_base, g_mod_size);
#endif
}

static int load_offsets(void) {
    if (koff_load_file(KOFF_PATH_1)) return 1;
    if (koff_load_file(KOFF_PATH_2)) return 1;
    LOGI("boot: khong co file offset -> userland mode");
    return 0;
}

int kern_boot_stealth(void) {
    int steps = 0;

    /* 0. range của module (luôn cần, kể cả userland) */
    resolve_module_range();

    /* 1. offset */
    if (!koff_active()) {
        if (!load_offsets()) {
            LOGI("boot: buoc 1 fail (offset)");
            g_active = false;
            return 0;
        }
    }
    steps++;

    /* 2. backend kernel */
    if (!kern_init() || !kern_ready()) {
        LOGI("boot: buoc 2 fail (backend) -> userland");
        g_active = false;
        return steps;
    }
    steps++;

    /* 3. verify offset */
    if (!kproc_verify_offsets()) {
        LOGE("boot: buoc 3 fail (offset khong khop) -> dung lai");
        g_active = false;
        return steps;
    }
    steps++;

    kproc_ref_t me;
    if (!kproc_self(&me)) {
        LOGI("boot: khong lay duoc proc -> dung");
        g_active = false;
        return steps;
    }

    /* 4. csflags */
    if (csflag_grant_self()) steps++;
    else LOGE("boot: buoc 4 fail (csflags)");

    /* 5. ẩn image khỏi dyld list */
    int imgs = hide_all_images();
    if (imgs > 0) steps++;
    else LOGD("boot: buoc 5 khong an duoc image nao");

    /* 6. ẩn vùng nhớ của module */
    if (g_mod_base) {
        if (hide_vm_region(g_mod_base, (size_t)g_mod_size)) steps++;
        else LOGD("boot: buoc 6 fail (vm region)");
    }

    g_active = steps >= 5;
    LOGI("boot: xong %d buoc (hide %d image, backend %s, base %#llx)",
         steps, imgs, kern_backend_name(), (unsigned long long)kern_base());
    return steps;
}

void kern_stealth_stop(void) {
    /* không khôi phục ảnh đã ẩn (không cần thiết khi process sống);
       chỉ nhả backend + khôi phục csflags để tránh lệch trạng thái. */
    csflag_restore();
    kern_fini();
    g_active = false;
    LOGI("boot: stop");
}
